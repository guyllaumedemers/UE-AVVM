//Copyright(c) 2025 gdemers
//
//Permission is hereby granted, free of charge, to any person obtaining a copy
//of this software and associated documentation files(the "Software"), to deal
//in the Software without restriction, including without limitation the rights
//to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
//copies of the Software, and to permit persons to whom the Software is
//furnished to do so, subject to the following conditions :
//
//The above copyright notice and this permission notice shall be included in all
//copies or substantial portions of the Software.
//
//THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
//AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//SOFTWARE.
#include "ActorInventoryComponent.h"

#include "AVVMCharacter.h"
#include "AVVMDoesActorSupportInstanceIdentifier.h"
#include "AVVMDoesActorSupportStateBinding.h"
#include "AVVMGameSession.h"
#include "AVVMLogger.h"
#include "AVVMNotificationSubsystem.h"
#include "AVVMReplicatedTagComponent.h"
#include "AVVMSaveGame.h"
#include "AVVMScopedUtils.h"
#include "AVVMToolkitUtils.h"
#include "InventoryExecutionContextParams.h"
#include "InventoryExecutionContextRule.h"
#include "InventoryManagerSubsystem.h"
#include "InventoryProvider.h"
#include "InventorySampleModule.h"
#include "InventoryUtils.h"
#include "ItemObject.h"
#include "NonReplicatedLoadoutObject.h"
#include "Ability/AVVMAbilityUtils.h"
#include "Backend/AVVMOnlineBackendUtils.h"
#include "Backend/AVVMOnlineEncodingUtils.h"
#include "Backend/AVVMOnlineInventory.h"
#include "Data/ItemDefinitionDataAsset.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "ProfilingDebugging/CountersTrace.h"
#include "Resources/AVVMResourceManagerComponent.h"
#include "Resources/AVVMResourceProvider.h"
#include "Tags/InventoryTags.h"
#include "UI/InventoryNotificationPayload.h"

#if WITH_AUTOMATION_TESTS
#include "AutomatedTest/AVVMAutomatedTestResourceValidationManager.h"
#include "AutomatedTest/AutomatedTestInventoryValidationManager.h"
#endif

TRACE_DECLARE_INT_COUNTER(UActorInventoryComponent_InstanceCounter, TEXT("Inventory Component Instance Counter"));
// @gdemers external linkage for property FName sharing.
INVENTORYSAMPLE_API extern const FName InventoryProviderPayloads{TEXT("InventoryProviderPayloads")};

TArray<int32> FInventoryDataResolverHelper::GetElementDependencies(const UObject* Outer, const int32 ElementId) const
{
	if (!IsValid(Outer))
	{
		return TArray<int32>{};
	}

	TArray<int32> OutResults{};

	const auto* Character = Cast<AAVVMCharacter>(Outer);
	if (IsValid(Character) && Character->IsPlayerControlled())
	{
		OutResults = UInventoryUtils::GetBackendProviderPlayerFilteredInventoryIds(Outer, ElementId/*calling Player UniqueId*/);
	}
	else
	{
		// @gdemers we are attempting to initialize the inventory of a child actor that depends on a resource provider.
		// example : if a weapon had an inventory component (which isnt the case, but could be).
		const auto* OwningOuter = Outer->GetTypedOuter<AAVVMCharacter>();
		if (IsValid(OwningOuter) && UAVVMToolkitUtils::IsBlueprintScriptInterfaceValid<UAVVMResourceProvider>(OwningOuter))
		{
			const int32 OuterInstancedId = IAVVMDoesActorSupportInstanceIdentifier::Execute_GetInstancedId(Outer);
			const int32 TargetUniqueId = IAVVMResourceProvider::Execute_GetProviderUniqueId(OwningOuter);
			const TArray<int32> InventoryDependencyGraph = UInventoryUtils::GetBackendProviderDependentActorFilteredInventoryIds(Outer, TargetUniqueId/*owning Player UniqueId*/, ElementId/*calling Actor PhysicalGlobalId*/, OuterInstancedId);
			const TArray<int32> PrivateItemIds = UInventoryUtils::GetBackendProviderPlayerFilteredInventoryIds(Outer, TargetUniqueId);
			OutResults = UInventoryUtils::FilterSet(PrivateItemIds, InventoryDependencyGraph);
		}
	}

	return OutResults;
}

UActorInventoryComponent::UActorInventoryComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bAllowTickBatching = false;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
	SetIsReplicatedByDefault(true);

	bReplicateUsingRegisteredSubObjectList = true;
}

void UActorInventoryComponent::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;
	
	// @gdemers should be different based on gameplay requirements. i.e a shop with inventory should replicate all items (COND_None)
	// on client connection, but a character should only replicate inventory items specific to the connection owner (COND_AutonomousOnly/COND_InitOrOwner).
	Params.Condition = InventoryRepCondition;

	DOREPLIFETIME_WITH_PARAMS_FAST(UActorInventoryComponent, ComponentStateTags, Params);
	DOREPLIFETIME_WITH_PARAMS_FAST(UActorInventoryComponent, Items, Params);

	Params.Condition = COND_None;
	DOREPLIFETIME_WITH_PARAMS_FAST(UActorInventoryComponent, NonReplicatedLoadout, Params);
}

void UActorInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

#if WITH_AUTOMATION_TESTS
	UAutomatedTestInventoryValidationManager::Static_RegisterComponent(GetWorld(), this);
#endif

	QueueingMechanism = MakeShared<FItemSpawnerQueuingMechanism>();

	const auto* Outer = GetTypedOuter<AActor>();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	TRACE_COUNTER_INCREMENT(UActorInventoryComponent_InstanceCounter);
	AVVM_LOGGER_LOG(LogInventorySample,
	                Outer,
	                Outer,
	                TEXT("Adding %s."),
	                *GetNameSafe(UActorInventoryComponent::StaticClass()));

	OwningOuter = Outer;

#if WITH_SERVER_CODE
	if (!Outer->HasAuthority())
	{
		return;
	}

	if (bShouldAsyncLoadOnBeginPlay)
	{
		RequestItems(Outer);
	}

	auto* TagComponent = Outer->GetComponentByClass<UAVVMReplicatedTagComponent>();
	if (IsValid(TagComponent))
	{
		TagComponent->OnReplicatedTagChanged.AddUniqueDynamic(this, &UActorInventoryComponent::OnOuterTagChanged);
	}

	bool bDoesSupportLoadout = false;

	auto* Character = Cast<AAVVMCharacter>(Outer);
	if (IsValid(Character))
	{
		bDoesSupportLoadout = true;
	}

	if (!NonReplicatedLoadoutClass.IsNull() && bDoesSupportLoadout)
	{
		FStreamableDelegate Callback;
		Callback.BindUObject(this, &UActorInventoryComponent::OnLoadoutObjectRetrieved);
		LoadoutHandle = UAssetManager::Get().LoadAssetList({NonReplicatedLoadoutClass.ToSoftObjectPath()}, Callback);
	}
#endif
}

void UActorInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

#if WITH_AUTOMATION_TESTS
	UAutomatedTestInventoryValidationManager::Static_UnregisterComponent(GetWorld(), this);
#endif
	
	// @gdemers enforce cancelling running async process during actor destruction.
	for (auto Iterator = ItemHandleSystem.CreateIterator(); Iterator; ++Iterator)
	{
		const TSharedPtr<FStreamableHandle>& Tuple = Iterator->Value;
		if (Tuple.IsValid())
		{
			Tuple->CancelHandle();
		}
	}

	if (LoadoutHandle.IsValid())
	{
		LoadoutHandle->CancelHandle();
	}

	OnNewActorStateBoundHandles.Reset();
	QueueingMechanism.Reset();
	ItemHandleSystem.Reset();
	LoadoutHandle.Reset();
	PrivateItemIds.Reset();

	if (IsValid(NonReplicatedLoadout))
	{
		RemoveReplicatedSubObject(NonReplicatedLoadout);
	}
	
	for (auto Iterator = Items.CreateIterator(); Iterator; ++Iterator)
	{
		RemoveReplicatedSubObject(Iterator->Get());
		Iterator.RemoveCurrentSwap();
	}

	const AActor* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}
	
	AVVM_LOGGER_LOG(LogInventorySample,
					Outer,
					Outer,
					TEXT("Removing %s."),
					*GetNameSafe(UActorInventoryComponent::StaticClass()));

#if WITH_SERVER_CODE
	if (Outer->HasAuthority())
	{
		auto* TagComponent = Outer->GetComponentByClass<UAVVMReplicatedTagComponent>();
		if (IsValid(TagComponent))
		{
			TagComponent->OnReplicatedTagChanged.RemoveAll(this);
		}
	}
#endif

	OwningOuter.Reset();
}

UActorInventoryComponent* UActorInventoryComponent::GetActorComponent(const AActor* NewActor)
{
	return IsValid(NewActor) ? NewActor->GetComponentByClass<UActorInventoryComponent>() : nullptr;
}

void UActorInventoryComponent::RequestItems(const AActor* Outer)
{
	if (!IsValid(Outer) || !ensureAlwaysMsgf(Outer->HasAuthority(),
	                                         TEXT("Outer isn't Authoritative and cannot request loading items!")))
	{
		return;
	}

	const bool bResult = UAVVMToolkitUtils::IsBlueprintScriptInterfaceValid<UInventoryProvider>(Outer);
	if (!bResult)
	{
		return;
	}

	MARK_PROPERTY_DIRTY_FROM_NAME(UActorInventoryComponent, Items, this);
	for (auto Iterator = Items.CreateIterator(); Iterator; ++Iterator)
	{
		RemoveReplicatedSubObject(Iterator->Get());
		Iterator.RemoveCurrentSwap();
	}

	EItemSrcType OutSrcType = EItemSrcType::None;
	const bool bIsValid = UInventoryUtils::GetOuterSourceType(Outer, OutSrcType);
	if (!bIsValid)
	{
		return;
	}

	AVVM_LOGGER_LOG(LogInventorySample,
	                Outer,
	                Outer,
	                TEXT("Requesting item type %s."),
	                EnumToString(OutSrcType));

	const bool bIsItemSrcStatic = EnumHasAnyFlags(OutSrcType, EItemSrcType::Static);
	if (bIsItemSrcStatic)
	{
		// @gdemers for standalone game (example : story mode), we want to be able to load from save file
		// which just means that, on ftue, we load the Data Asset once, and serialize to disk. The next time, based on progression,
		// we load registries previously serialized from disk using our {IAVVMResourceProvider::GetResourceProviderId}.
		IInventoryProvider::Execute_RequestItemsFromDataAsset(Outer);
	}
	else
	{
		// @gdemers using the Outer UniqueId, request the associated entry on backend {FAVVMPlayerProfile.UniqueId} or otherwise if
		// your backend tracks Actors differently. See AAVVMGameSession::Static_GetPlayerProfileId for profile access.
		// https://miro.com/app/board/uXjVJYdFx2Y=/?share_link_id=345226885183
		// Note : I would suggest using Data Asset to define the scheme of gameplay actors that don't evolve over time, and
		// keep the microservice request to be specific to your player account/character.
		IInventoryProvider::Execute_RequestItemsFromMicroService(Outer);
	}
}

void UActorInventoryComponent::SetupItemObjects(const TArray<UObject*>& NewResources)
{
	const AActor* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	if (!ensureAlwaysMsgf(!NewResources.IsEmpty(),
	                      TEXT("Attempting to load invalid Item set on Outer \"%s\"."),
	                      *GetNameSafe(Outer)))
	{
		return;
	}

	TArray<FSoftObjectPath> DeferredItems;
	for (const UObject* Resource : NewResources)
	{
		const auto* ItemAsset = Cast<UItemDefinitionDataAsset>(Resource);
		if (!IsValid(ItemAsset))
		{
			continue;
		}

		if (!ItemAsset->CanAccessItem(ComponentStateTags, ComponentStateTags))
		{
			AVVM_LOGGER_LOG(LogInventorySample,
			                Outer,
			                Outer,
			                TEXT("Failed to meet %s Requirements."),
			                *GetNameSafe(ItemAsset));

			continue;
		}
		
		DeferredItems.Add(ItemAsset->GetItemObjectClass().ToSoftObjectPath());
		AVVM_LOGGER_LOG(LogInventorySample,
		                Outer,
		                Outer,
		                TEXT("%s pending request queued."),
		                *GetNameSafe(ItemAsset));
	}

	if (DeferredItems.IsEmpty())
	{
		return;
	}

#if WITH_AUTOMATION_TESTS
	UAVVMAutomatedTestResourceValidationManager::Static_IncrementUObjectRequested(GetWorld(), this, DeferredItems.Num());
#endif

	const auto Token = FItemToken::MakeToken();

	FStreamableDelegate Callback;
	Callback.BindUObject(this, &UActorInventoryComponent::OnItemsRetrieved, Token);

	TSharedPtr<FStreamableHandle>& OutResult = ItemHandleSystem.FindOrAdd(Token.UniqueId);
	OutResult = UAssetManager::Get().LoadAssetList(DeferredItems, Callback);
}

void UActorInventoryComponent::SetupItemActors(const TArray<UObject*>& NewResources)
{
	if (!ensureAlwaysMsgf(!NewResources.IsEmpty(),
	                      TEXT("Attempting to load invalid Item set on Outer \"%s\"."),
	                      *GetNameSafe(OwningOuter.Get())))
	{
		return;
	}

	if (!ensureAlwaysMsgf(QueueingMechanism.IsValid(), TEXT("QueueingMechanism invalid!")))
	{
		return;
	}

	UItemObject* ItemObject = QueueingMechanism->PeekItem();
	if (!IsValid(ItemObject))
	{
		return;
	}

#if WITH_AUTOMATION_TESTS
	UAVVMAutomatedTestResourceValidationManager::Static_IncrementRegistryIdLoaded(GetWorld(), this);
	UAVVMAutomatedTestResourceValidationManager::Static_IncrementUObjectRequested(GetWorld(), this);
#endif

	FOnRequestItemActorClassComplete Callback;
	Callback.BindDynamic(this, &UActorInventoryComponent::OnItemActorClassRetrieved);
	ItemObject->GetItemActorClassAsync(NewResources[0], Callback);
}

const TInstancedStruct<FAVVMDataResolverHelper>& UActorInventoryComponent::GetInventoryDataResolverHelper()
{
	static auto Helper = FAVVMDataResolverHelper::Make<FInventoryDataResolverHelper>();
	return Helper;
}

TInstancedStruct<FAVVMExecutionContextRule> UActorInventoryComponent::GetDropRule() const
{
	return FAVVMExecutionContextRule::Make<FDropRule>();
}

TInstancedStruct<FAVVMExecutionContextRule> UActorInventoryComponent::GetPickupRule() const
{
	return FAVVMExecutionContextRule::Make<FPickupRule>();
}

TInstancedStruct<FAVVMExecutionContextRule> UActorInventoryComponent::GetSwapRule() const
{
	return FAVVMExecutionContextRule::Make<FSwapRule>();
}

TInstancedStruct<FAVVMExecutionContextRule> UActorInventoryComponent::GetConsumeRule() const
{
	return FAVVMExecutionContextRule::Make<FConsumeRule>();
}

const TArray<UItemObject*>& UActorInventoryComponent::GetItems() const
{
	return Items;
}

bool UActorInventoryComponent::HasPartialMatch(const FGameplayTagContainer& Compare) const
{
	return Compare.HasAnyExact(ComponentStateTags);
}

bool UActorInventoryComponent::HasExactMatch(const FGameplayTagContainer& Compare) const
{
	return Compare.HasAllExact(ComponentStateTags);
}

void UActorInventoryComponent::Drop(UItemObject* PendingDropItemObject)
{
	const auto Ctx = FAVVMExecutionContextParams::Make<FDropContextParams>(PendingDropItemObject);
	const auto Rule = GetDropRule();
	const bool bWasSuccess = UAVVMExecutionContextUtils::CanExecute(this, Ctx, Rule);
	if (bWasSuccess)
	{
		if ((GetOwnerRole() == ROLE_Authority))
		{
			OnDrop(PendingDropItemObject);
		}
		else
		{
			Server_Drop(PendingDropItemObject);
		}
	}

#if WITH_EDITOR
	if (!IsNetMode(NM_DedicatedServer))
#endif
	{
		UE_AVVM_NOTIFY_IF_PC_LOCALLY_CONTROLLED(this,
		                                        TAG_INVENTORYSAMPLE_ITEM_NOTIFICATION_DROP,
		                                        GetTypedOuter<APlayerController>(),
		                                        GetTypedOuter<AActor>(),
		                                        FAVVMNotificationPayload::Make<FInventoryNotificationPayload>(PendingDropItemObject, nullptr, bWasSuccess));
	}
}

void UActorInventoryComponent::Pickup(UItemObject* PendingPickupItemObject)
{
	const auto Ctx = FAVVMExecutionContextParams::Make<FPickupContextParams>(PendingPickupItemObject);
	const auto Rule = GetPickupRule();
	const bool bWasSuccess = UAVVMExecutionContextUtils::CanExecute(this, Ctx, Rule);
	if (bWasSuccess)
	{
		if ((GetOwnerRole() == ROLE_Authority))
		{
			OnPickup(PendingPickupItemObject);
		}
		else
		{
			Server_Pickup(PendingPickupItemObject);
		}
	}

#if WITH_EDITOR
	if (!IsNetMode(NM_DedicatedServer))
#endif
	{
		UE_AVVM_NOTIFY_IF_PC_LOCALLY_CONTROLLED(this,
		                                        TAG_INVENTORYSAMPLE_ITEM_NOTIFICATION_PICKUP,
		                                        GetTypedOuter<APlayerController>(),
		                                        GetTypedOuter<AActor>(),
		                                        FAVVMNotificationPayload::Make<FInventoryNotificationPayload>(PendingPickupItemObject, nullptr, bWasSuccess));
	}
}

void UActorInventoryComponent::Swap(UItemObject* SrcItemObject, UItemObject* DestItemObject)
{
	const auto Ctx = FAVVMExecutionContextParams::Make<FSwapContextParams>(SrcItemObject, DestItemObject);
	const auto Rule = GetSwapRule();
	const bool bWasSuccess = UAVVMExecutionContextUtils::CanExecute(this, Ctx, Rule);
	if (bWasSuccess)
	{
		if ((GetOwnerRole() == ROLE_Authority))
		{
			OnSwap(SrcItemObject, DestItemObject);
		}
		else
		{
			Server_Swap(SrcItemObject, DestItemObject);
		}
	}

#if WITH_EDITOR
	if (!IsNetMode(NM_DedicatedServer))
#endif
	{
		UE_AVVM_NOTIFY_IF_PC_LOCALLY_CONTROLLED(this,
		                                        TAG_INVENTORYSAMPLE_ITEM_NOTIFICATION_SWAP,
		                                        GetTypedOuter<APlayerController>(),
		                                        GetTypedOuter<AActor>(),
		                                        FAVVMNotificationPayload::Make<FInventoryNotificationPayload>(SrcItemObject, DestItemObject, bWasSuccess));
	}
}

void UActorInventoryComponent::Consume(const int32 Value)
{
	const auto Ctx = FAVVMExecutionContextParams::Make<FConsumeContextParams>(NonReplicatedLoadout, Value);
	const auto Rule = GetConsumeRule();
	const bool bWasSuccess = UAVVMExecutionContextUtils::CanExecute(this, Ctx, Rule);
	if (bWasSuccess)
	{
		if ((GetOwnerRole() == ROLE_Authority))
		{
			OnConsume(Value);
		}
		else
		{
			Server_Consume(Value);
		}
	}

#if WITH_EDITOR
	if (!IsNetMode(NM_DedicatedServer))
#endif
	{
		UE_AVVM_NOTIFY_IF_PC_LOCALLY_CONTROLLED(this,
		                                        TAG_INVENTORYSAMPLE_ITEM_NOTIFICATION_CONSUME,
		                                        GetTypedOuter<APlayerController>(),
		                                        IsValid(NonReplicatedLoadout) ? NonReplicatedLoadout->GetActiveItemActor() : nullptr,
		                                        FAVVMNotificationPayload::Make<FConsumptionPayload>( NonReplicatedLoadout, Value, bWasSuccess));
	}
}

void UActorInventoryComponent::OnItemsRetrieved(FItemToken ItemToken)
{
	const TSharedPtr<FStreamableHandle>* OutResult = ItemHandleSystem.Find(ItemToken.UniqueId);
	if (!ensure(OutResult != nullptr && OutResult->IsValid()))
	{
		return;
	}

	const AActor* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Owning Actor invalid!")))
	{
		return;
	}
	
	EItemSrcType OutSrcType = EItemSrcType::None;
	const bool bIsValid = UInventoryUtils::GetOuterSourceType(Outer, OutSrcType);
	if (!bIsValid)
	{
		return;
	}

	TArray<UObject*> OutStreamableAssets{};
	(*OutResult)->GetLoadedAssets(OutStreamableAssets);

#if WITH_AUTOMATION_TESTS
	UAVVMAutomatedTestResourceValidationManager::Static_IncrementUObjectLoaded(GetWorld(), this, OutStreamableAssets.Num());
#endif

	MARK_PROPERTY_DIRTY_FROM_NAME(UActorInventoryComponent, Items, this);
	// @gdemers cache array before to invoke OnRep on server.
	TArray<UItemObject*> OldItems = Items;
	for (UObject* StreamableAsset : OutStreamableAssets)
	{
		const auto* ItemObjectClass = Cast<UClass>(StreamableAsset);
		if (!IsValid(ItemObjectClass))
		{
			continue;
		}

		auto* NewItem = NewObject<UItemObject>(this, ItemObjectClass);
		if (!IsValid(NewItem))
		{
			continue;
		}

		// @gdemers initialize our ItemObject runtime representation. This integer encapsulate
		// information about storage, position within storage, item stack count, etc...
		int32 PrivateItemId = INDEX_NONE;

		const bool bIsItemSrcStatic = EnumHasAnyFlags(OutSrcType, EItemSrcType::Static);
		if (bIsItemSrcStatic)
		{
			PrivateItemId = UItemObjectUtils::RuntimeInitStaticItem(Outer,
			                                                        PrivateItemIds,
			                                                        NewItem);
		}
		else
		{
			PrivateItemId = UItemObjectUtils::RuntimeInitOnlineItem(Outer,
			                                                        PrivateItemIds,
			                                                        UActorInventoryComponent::GetInventoryDataResolverHelper(),
			                                                        NewItem);
		}

#if WITH_AUTOMATION_TESTS
		UAutomatedTestInventoryValidationManager::Static_PushPrivateItemId(GetWorld(), this, PrivateItemId);
#endif

		if (ensureAlwaysMsgf(PrivateItemId != INDEX_NONE, TEXT("Couldn't initialize Item with a valid ItemId.")) ||
			ensureAlwaysMsgf(!PrivateItemIds.Contains(PrivateItemId), TEXT("Attempting to initialized a UItemObject with duplicated PrivateItemId value.")))
		{
			PrivateItemIds.Add(PrivateItemId);
			AddReplicatedSubObject(NewItem);
			Items.Add(NewItem);
		}
	}

	// @gdemers try spawn item actor based on outer representation.
	TrySpawnEquipItem(Outer);

	// @gdemers allow initialization of loadout object based held items. 
	OnRep_ItemCollectionChanged(OldItems);

	// @gdemers we have just initialized our component with new entries. validate our bounds between sessions.
	CheckBounds();
}

void UActorInventoryComponent::OnRep_ItemCollectionChanged(const TArray<UItemObject*>& OldItemObjects)
{
	// @gdemers PIE, NetMode=Client, 2 Viewports assert on nullptr OwningOuter due to racing conditions between initial replication
	// and Component::BeginPlay.
	if (!HasBegunPlay())
	{
		return;
	}
	
	auto* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Actor!")))
	{
		return;
	}

	const int32 OldSize = OldItemObjects.Num();
	const int32 NewSize = Items.Num();

	FStringView SV;
	if (NewSize == OldSize)
	{
		SV = TEXT("has identical Size. We may have Swapped Items!");
	}
	else if (NewSize > OldSize)
	{
		SV = TEXT("has increased!");
	}
	else
	{
		SV = TEXT("has decreased!");
	}

	AVVM_LOGGER_LOG(LogInventorySample,
	                Outer,
	                Outer,
	                TEXT("Item Collection modified. %s"),
	                SV.GetData());

	if (IsValid(NonReplicatedLoadout))
	{
		NonReplicatedLoadout->HandleItemCollectionChanged(Items, OldItemObjects);
	}
}

void UActorInventoryComponent::TrySpawnEquipItem(const AActor* Outer)
{
	const bool bResult = UAVVMToolkitUtils::IsBlueprintScriptInterfaceValid<UInventoryProvider>(Outer);
	if (!bResult)
	{
		return;
	}

	const bool bDoesSupportSpawnOnLoad = IInventoryProvider::Execute_DoesSupportSpawnOnLoad(Outer);
	if (!bDoesSupportSpawnOnLoad)
	{
		return;
	}

	auto* ResourceManagerComponent = IAVVMResourceProvider::Execute_GetResourceManagerComponent(Outer);
	if (!ensureAlwaysMsgf(IsValid(ResourceManagerComponent), TEXT("Outer doesn't return valid AVVMResourceManagerComponent!")))
	{
		return;
	}

	UItemObject* NewItem = nullptr;
	if (!Items.IsEmpty())
	{
		NewItem = Items.Last();
	}

	if (!IsValid(NewItem))
	{
		return;
	}

	// @gdemers configure runtime state of the item based on if it's held by the outer or just sits in the inventory.
	const bool bIsItemEquipped = IInventoryProvider::Execute_IsItemEquipped(Outer, NewItem);
	if (!bIsItemEquipped)
	{
		return;
	}

	// @gdemers update runtime state for the item to equip.
	// Note : this doesn't imply that the item is visible, only equip, and may not have an Actor in play.
	NewItem->ModifyRuntimeState(FGameplayTagContainer{TAG_INVENTORYSAMPLE_ITEM_STATE_EQUIPPED}, {});

	// @gdemers we want to prevent spawning item actors that don't require visual representation.
	FGameplayTagContainer ActorSpawnConditions{};
	ActorSpawnConditions.AddTag(TAG_INVENTORYSAMPLE_ITEM_VISIBILITY_ONLY_WHEN_ACTIVE);
	ActorSpawnConditions.AddTag(TAG_INVENTORYSAMPLE_ITEM_VISIBILITY_ALWAYS_VISIBLE);
	
	const bool bShouldProviderEnforceVisibility = IInventoryProvider::Execute_ShouldProviderEnforceVisibility(Outer);
	if (bShouldProviderEnforceVisibility || NewItem->DoesBehaviourHasPartialMatch(ActorSpawnConditions))
	{
		// @gdemers update runtime state for the item to spawn. This imply that any action executed by an external system
		// on an UItemObject while its counter-part actor is spawning will not proceed, and should be deferred.
		NewItem->ModifyRuntimeState(FGameplayTagContainer{TAG_INVENTORYSAMPLE_ITEM_STATE_PENDING_SPAWN}, {});
		RequestItemActor(ResourceManagerComponent, NewItem);
	}
}

void UActorInventoryComponent::RequestItemActor(UAVVMResourceManagerComponent* ResourceManagerComponent,
                                                UItemObject* NewItem)
{
	const AActor* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	if (!ensureAlwaysMsgf(QueueingMechanism.IsValid(), TEXT("QueueingMechanism invalid!")))
	{
		return;
	}

	const auto RequestItemSpawning = [](const TWeakObjectPtr<UActorInventoryComponent>& NewActorInventoryComponent,
	                                    const TWeakObjectPtr<UAVVMResourceManagerComponent>& NewResourceManagerComponent,
	                                    const TWeakObjectPtr<UItemObject>& ItemToSpawn)
	{
		if (!ensureAlwaysMsgf(NewActorInventoryComponent.IsValid(), TEXT("WeakObjectPtr to Actor Inventory Component Invalid!")) ||
			!ensureAlwaysMsgf(NewResourceManagerComponent.IsValid(), TEXT("WeakObjectPtr to Resource Manager Component Invalid!")) ||
			!ensureAlwaysMsgf(ItemToSpawn.IsValid(), TEXT("WeakObjectPtr to ItemObject Invalid!")))
		{
			return;
		}

		const AActor* NewOuter = NewActorInventoryComponent->OwningOuter.Get();
		AVVM_LOGGER_LOG(LogInventorySample,
		                NewOuter,
		                NewOuter,
		                TEXT("Executing Spawn Item Request for %s"),
		                *GetNameSafe(ItemToSpawn.Get()));

#if WITH_AUTOMATION_TESTS
		UAVVMAutomatedTestResourceValidationManager::Static_IncrementRegistryIdRequested(NewActorInventoryComponent->GetWorld(), NewActorInventoryComponent.Get());
#endif

		NewResourceManagerComponent->RequestAsyncLoading(ItemToSpawn->GetItemActorId(), {});
	};

	const auto NewRequest = FOnAsyncSpawnRequestDeferred::CreateWeakLambda(this,
	                                                                       RequestItemSpawning,
	                                                                       this,
	                                                                       ResourceManagerComponent,
	                                                                       NewItem);

	const bool bHasPendingRequest = QueueingMechanism->PushDeferredItem(NewItem, NewRequest);
	if (bHasPendingRequest)
	{
		AVVM_LOGGER_LOG(LogInventorySample,
		                Outer,
		                Outer,
		                TEXT("Spawn Item Request for %s was Deferred."),
		                *GetNameSafe(NewItem));
	}
}

void UActorInventoryComponent::OnItemActorClassRetrieved(const UClass* NewActorClass,
                                                         const FSoftObjectPath& NewActorAttributeSetSoftObjectPath,
                                                         UItemObject* NewItemObject)
{
	const auto ScopedSafety = [](TSharedPtr<FItemSpawnerQueuingMechanism> NewQueueingMechanism)
	{
		if (ensureAlwaysMsgf(NewQueueingMechanism.IsValid(),
		                     TEXT("QueueingMechanism invalid!")))
		{
			NewQueueingMechanism->TryExecuteNextRequest(true);
		}
	};

	auto Callback = FSimpleDelegate::CreateWeakLambda(this, ScopedSafety, QueueingMechanism);
	FAVVMScopedDelegate ScopedDelegate{MoveTemp(Callback)};

	const AActor* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer),
	                      TEXT("Invalid Outer!")))
	{
		return;
	}

	if (!ensureAlwaysMsgf(IsValid(NewItemObject),
	                      TEXT("Trying to access invalid UItemObject during initialization process.")))
	{
		return;
	}

#if WITH_AUTOMATION_TESTS
	UAVVMAutomatedTestResourceValidationManager::Static_IncrementUObjectLoaded(GetWorld(), this);
#endif

	FItemActorSpawnContextArgs Params{};
	Params.ActorClass = NewActorClass;
	Params.AttributeSetSoftObjectPath = NewActorAttributeSetSoftObjectPath;
	Params.Outer = const_cast<AActor*>(Outer);

	// @gdemers handle actor creation.
	AActor* ItemActor = NewItemObject->SpawnActor(Params);
	if (!ensureAlwaysMsgf(IsValid(ItemActor), TEXT("World Failed to create Item Actor!")))
	{
		return;
	}

	// @gdemers handle reacting to actor binding to a parent, i.e imply we have an anim instance linked when called.
	const bool bShouldNotifyUponBinding = ItemActor->Implements<UAVVMDoesActorSupportStateBinding>();
	if (!bShouldNotifyUponBinding)
	{
		return;
	}

	// TODO @gdemers find a way to improve on number of notification so we only bind/execute
	// for the relevant instance. Instead of all impl of the interface.
	const auto OnNewActorStatBound = IAVVMDoesActorSupportStateBinding::FOnNewActorStateBoundDelegate::FDelegate::CreateUObject(this, &UActorInventoryComponent::OnNewActorStateBound, TWeakObjectPtr(NewItemObject));

	auto StateBinding = TScriptInterface<IAVVMDoesActorSupportStateBinding>(ItemActor);
	OnNewActorStateBoundHandles.Add(ItemActor, StateBinding->OnNewActorStateBoundDelegate_Add(OnNewActorStatBound));

	// @gdemers we may have already call the state bound delegate, and finished spawning our ItemActor.
	if (ItemActor->HasActorBegunPlay())
	{
		StateBinding->NotifyOnNewActorStateBound();
	}
}

void UActorInventoryComponent::OnLoadoutObjectRetrieved()
{
	if (!LoadoutHandle.IsValid())
	{
		return;
	}

	TArray<UObject*> OutResources;
	LoadoutHandle->GetLoadedAssets(OutResources);

	for (const UObject* Resource : OutResources)
	{
		const auto* NewLoadoutClass = Cast<UClass>(Resource);
		if (!IsValid(NewLoadoutClass))
		{
			continue;
		}

		MARK_PROPERTY_DIRTY_FROM_NAME(UActorInventoryComponent, NonReplicatedLoadout, this);
		NonReplicatedLoadout = NewObject<UNonReplicatedLoadoutObject>(this, NewLoadoutClass);
		AddReplicatedSubObject(NonReplicatedLoadout);

		// @gdemers server initialize loadout based on latest state cache.
		NonReplicatedLoadout->Client_Init();
		NonReplicatedLoadout->HandleItemCollectionChanged(Items, TArray<UItemObject*>());
	}
}

void UActorInventoryComponent::OnDrop(UItemObject* ItemObject)
{
	if (!IsValid(ItemObject))
	{
		return;
	}

	const bool bDoesContains = Items.Contains(ItemObject);
	if (!ensureAlwaysMsgf(bDoesContains, TEXT("Item no longer exist. Possible racing condition.")))
	{
		return;
	}

	TArray<UItemObject*> OldItems = Items;

	MARK_PROPERTY_DIRTY_FROM_NAME(UActorInventoryComponent, Items, this);
	RemoveReplicatedSubObject(ItemObject);
	Items.Remove(ItemObject);

	OnRep_ItemCollectionChanged(OldItems);

	// @gdemers validate inventory bounds between removal, and remove any flags applied due to possible previous overflow.
	CheckBounds();

	// @gdemers update our backend or file to disk.
	EItemSrcType OutSrcType = EItemSrcType::None;
	const bool bIsValid = UInventoryUtils::GetOuterSourceType(OwningOuter.Get(), OutSrcType);
	if (bIsValid)
	{
		const bool bIsItemSrcStatic = EnumHasAnyFlags(OutSrcType, EItemSrcType::Static);
		if (bIsItemSrcStatic)
		{
			// @gdemers update on disk representation of our inventory.
			CheckDisk();
		}
		else
		{
			// @gdemers update backend representation of our inventory.
			CheckBackend();
		}
	}
	
	// @gdemers handle invalidating the storage bits of the item encoding.
	UItemObjectUtils::NullifyStorage(ItemObject);

	// @gdemers Handle actor creation + UItemObject binding to World Actor created for
	// later retrieval during pickup.
	UItemObjectUtils::SpawnWorldItemActor(GetWorld(), ItemObject);
}

void UActorInventoryComponent::OnPickup(UItemObject* ItemObject)
{
	if (!IsValid(ItemObject))
	{
		return;
	}

	const TObjectPtr<UItemObject>* SearchResult = Items.FindByPredicate([InputItem = ItemObject](const UItemObject* SrcItem)
	{
		return IsValid(SrcItem) && SrcItem->CanStack(InputItem);
	});

	// @gdemers hard limit set by bit encoding to possible storage positions, and Ids.
	constexpr int32 StoragePositionBounds = UAVVMOnlineEncodingUtils::GetRangeAsBitMask(GET_STORAGE_POSITION_BIT_RANGE);
	constexpr int32 StorageIdBounds = UAVVMOnlineEncodingUtils::GetRangeAsBitMask(GET_STORAGE_VIRTUAL_GLOBAL_ID_BIT_RANGE);
	bool bDoesStackOverflow = false;

	// @gdemers we need to cache our original outer before updating the outer chain so we can destroy
	// the pickup actor owning the item.
	auto* SrcOuter = ItemObject->GetTypedOuter<AActor>();
	
	// @gdemers an entry already exist for us to support stacking.
	if ((SearchResult != nullptr) && IsValid(*SearchResult))
	{
		// @gdemers our stack was too big to fit the whole set, require inventory expansion.
		bDoesStackOverflow = (*SearchResult)->Stack(ItemObject);
	}
	else
	{
		// @gdemers we need to update the replication list of the owning outer to prevent duplicated replication
		// before changing the ownership chain
		if (IsValid(SrcOuter))
		{
			SrcOuter->RemoveReplicatedSubObject(ItemObject);
		}

		// @gdemers before being able to qualify storage, we need to handle ownership transfer as
		// the UItemObject manipulated component access via GetTypedOuter.
		ItemObject->Rename(nullptr, this);

		FStorageQualifierContextArgs Params{};
		Params.PrivateItemIds = PrivateItemIds;
		Params.StoragePositionBounds = StoragePositionBounds;
		Params.StorageIdBounds = StorageIdBounds;
		Params.CurrentStoragePosition = INDEX_NONE;
		Params.CurrentStorageId = INDEX_NONE;

		// @gdemers encode new storage position into UItemObject based on inventory available layout.
		UItemObjectUtils::QualifyStorage(this, Params, ItemObject);

		MARK_PROPERTY_DIRTY_FROM_NAME(UActorInventoryComponent, Items, this);
		AddReplicatedSubObject(ItemObject);
		Items.Add(ItemObject);

		// @gdemers validate inventory bounds following addition.
		CheckBounds();
	}

	bool bHasAvailableEntries = true;
	if (bDoesStackOverflow)
	{
		// @gdemers get storage information from the item onto which we attempted stacking, but generated an overflow from.
		int32 TargetStoragePosition = (*SearchResult)->GetRuntimeStoragePosition();
		int32 TargetStorageId = (*SearchResult)->GetRuntimeStorageId();

		// @gdemers add new entry in inventory with remaining stack count.
		// Note : UItemObject::Stack already handled updating the internal count for the existing slot but the remainder
		// held by the UItemObject may be greater than a new entry, so we need to split accordingly.
		MARK_PROPERTY_DIRTY_FROM_NAME(UActorInventoryComponent, Items, this);
		const int32 NumSplits = UItemObjectUtils::GetNumSplits(ItemObject);
		for (int32 i = 0; i < NumSplits; ++i)
		{
			bHasAvailableEntries = !HasPartialMatch(FGameplayTagContainer{TAG_INVENTORYSAMPLE_STORAGE_STATE_FULL});
			if (!bHasAvailableEntries)
			{
				break;
			}

			UItemObject* NewItemObjectEntry = UItemObjectUtils::SplitObject(this, ItemObject);
			if (IsValid(NewItemObjectEntry))
			{
				FStorageQualifierContextArgs Params{};
				Params.PrivateItemIds = PrivateItemIds;
				Params.StoragePositionBounds = StoragePositionBounds;
				Params.StorageIdBounds = StorageIdBounds;
				Params.CurrentStoragePosition = TargetStoragePosition;
				Params.CurrentStorageId = TargetStorageId;

				// @gdemers encode new storage position into UItemObject based on inventory latest layout.
				UItemObjectUtils::QualifyStorage(this, Params, NewItemObjectEntry);

				AddReplicatedSubObject(NewItemObjectEntry);
				Items.Add(NewItemObjectEntry);

				// @gdemers update our last assigned storage information if ever we have more content to assign.
				TargetStoragePosition = NewItemObjectEntry->GetRuntimeStoragePosition();
				TargetStorageId = NewItemObjectEntry->GetRuntimeStorageId();
			}

			// @gdemers validate inventory bounds between addition to prevent overflow based
			// on design configuration for the owning Actor.
			CheckBounds();
		}
	}

	// @gdemers update our backend or file to disk.
	EItemSrcType OutSrcType = EItemSrcType::None;
	const bool bIsValid = UInventoryUtils::GetOuterSourceType(OwningOuter.Get(), OutSrcType);
	if (bIsValid)
	{
		const bool bIsItemSrcStatic = EnumHasAnyFlags(OutSrcType, EItemSrcType::Static);
		if (bIsItemSrcStatic)
		{
			// @gdemers update on disk representation of our inventory.
			CheckDisk();
		}
		else
		{
			// @gdemers update backend representation of our inventory.
			CheckBackend();
		}
	}

	// @gdemers leave the owning actor in world for another player pickup.
	if (bDoesStackOverflow && !bHasAvailableEntries)
	{
		return;
	}

	// @gdemers destroy our owning interaction actor.
	UItemObjectUtils::DestroyWorldItemActor(SrcOuter);
}

void UActorInventoryComponent::OnSwap(UItemObject* SrcItemObject,
                                      UItemObject* DestItemObject)
{
	if (!IsValid(SrcItemObject) || !IsValid(DestItemObject))
	{
		return;
	}

	const int32 SrcStoragePosition = SrcItemObject->GetRuntimeStoragePosition();
	const int32 SrcStorageId = SrcItemObject->GetRuntimeStorageId();

	const int32 DestStoragePosition = DestItemObject->GetRuntimeStoragePosition();
	const int32 DestStorageId = DestItemObject->GetRuntimeStorageId();

	SrcItemObject->ModifyRuntimeStoragePosition(DestStoragePosition);
	SrcItemObject->ModifyRuntimeStorageId(DestStorageId);

	DestItemObject->ModifyRuntimeStoragePosition(SrcStoragePosition);
	DestItemObject->ModifyRuntimeStorageId(SrcStorageId);
}

void UActorInventoryComponent::OnConsume(const int32 Value)
{
	if (!IsValid(NonReplicatedLoadout))
	{
		return;
	}

	auto* CurrentItem = NonReplicatedLoadout->GetActiveItemObject();
	if (IsValid(CurrentItem))
	{
		const int32 OldStackCount = CurrentItem->GetRuntimeCount();
		CurrentItem->ModifyRuntimeStackCount(OldStackCount - Value, true);
	}
}

UActorInventoryComponent::FItemSpawnerQueuingMechanism::~FItemSpawnerQueuingMechanism()
{
	PendingSpawnRequests.Empty();
	QueuedItems.Empty();
}

bool UActorInventoryComponent::FItemSpawnerQueuingMechanism::PushDeferredItem(UItemObject* NewItem,
                                                                              const UActorInventoryComponent::FOnAsyncSpawnRequestDeferred& NewRequest) &
{
	QueuedItems.Add(NewItem);
	PendingSpawnRequests.Add(NewRequest);
	TryExecuteNextRequest();
	return HasPendingRequest();
}

bool UActorInventoryComponent::FItemSpawnerQueuingMechanism::TryExecuteNextRequest(const bool bCanDequeueFrontItem) &
{
	if (bCanDequeueFrontItem && !QueuedItems.IsEmpty())
	{
		QueuedItems.RemoveAtSwap(0);
	}

	if (!HasPendingRequest())
	{
		return true;
	}

	const bool bAreContainerEquals = QueuedItems.Num() == PendingSpawnRequests.Num();
	if (bAreContainerEquals)
	{
		// @gdemers TQueues dont support size...
		FOnAsyncSpawnRequestDeferred NextRequest = PendingSpawnRequests[0];
		PendingSpawnRequests.RemoveAtSwap(0);
		NextRequest.ExecuteIfBound();
	}

	return false;
}

bool UActorInventoryComponent::FItemSpawnerQueuingMechanism::HasPendingRequest() const &
{
	return !PendingSpawnRequests.IsEmpty();
}

UItemObject* UActorInventoryComponent::FItemSpawnerQueuingMechanism::PeekItem() const &
{
	TWeakObjectPtr<UItemObject> ItemObject = nullptr;
	if (!QueuedItems.IsEmpty())
	{
		ItemObject = QueuedItems[0].Get();
	}

	return ItemObject.Get();
}

void UActorInventoryComponent::Server_Drop_Implementation(UItemObject* PendingDropItemObject)
{
	Drop(PendingDropItemObject);
}

void UActorInventoryComponent::Server_Pickup_Implementation(UItemObject* PendingPickupItemObject)
{
	Pickup(PendingPickupItemObject);
}

void UActorInventoryComponent::Server_Swap_Implementation(UItemObject* SrcItemObject, UItemObject* DestItemObject)
{
	Swap(SrcItemObject, DestItemObject);
}

void UActorInventoryComponent::Server_Consume_Implementation(const int32 Value)
{
	Consume(Value);
}

void UActorInventoryComponent::ModifyRuntimeState(const FGameplayTagContainer& AddedTags, const FGameplayTagContainer& RemovedTags)
{
	MARK_PROPERTY_DIRTY_FROM_NAME(UActorInventoryComponent, ComponentStateTags, this);
	ComponentStateTags.RemoveTags(RemovedTags);
	ComponentStateTags.AppendTags(AddedTags);
}

void UActorInventoryComponent::CheckBackend() const
{
	const AActor* Outer = OwningOuter.Get();

	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")) ||
		!UAVVMToolkitUtils::IsNativeScriptInterfaceValid<const IAVVMResourceProvider>(Outer))
	{
		return;
	}

	// @gdemers target any actor type referencing this inventory component that may have a backend representation.
	// example : a shop with progression that tracks player purchases during gameplay. (Dead space does that!)
	const int32 TargetUniqueId = IAVVMResourceProvider::Execute_GetProviderUniqueId(Outer);
	if (!ensureAlwaysMsgf(TargetUniqueId != INDEX_NONE,
	                      TEXT("Actor \"%s\" isn't referencing a valid UniqueId based on IAVVMResourceProvider::GetProviderUniqueId implementation."),
	                      *GetNameSafe(Outer)))
	{
		return;
	}

	const TArray<int32> OldDependencies = UAVVMOnlineBackendUtils::GetElementDependencies(Outer, TargetUniqueId, UActorInventoryComponent::GetInventoryDataResolverHelper());
	const TArray<int32> NewDependencies = UInventoryUtils::GetRuntimeUniqueIds(Items);

	const bool bAreSetIdentical = UAVVMOnlineBackendUtils::CompareSet(OldDependencies, NewDependencies);
	if (ensureAlwaysMsgf((false == bAreSetIdentical),
	                     TEXT("Attempting backend update on identical Sets.")))
	{
		const FString NewProfile = AAVVMGameSession::Static_ModifyPlayerProfileInventory(Outer, TargetUniqueId, NewDependencies);
		UAVVMOnlineBackendUtils::Submit(this, TargetUniqueId, NewProfile);
	}
}

void UActorInventoryComponent::CheckDisk() const
{
	const AActor* Outer = OwningOuter.Get();

	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")) ||
		!UAVVMToolkitUtils::IsNativeScriptInterfaceValid<const IAVVMResourceProvider>(Outer))
	{
		return;
	}

	const int32 TargetUniqueId = IAVVMResourceProvider::Execute_GetProviderUniqueId(Outer);
	if (!ensureAlwaysMsgf(TargetUniqueId != INDEX_NONE,
	                      TEXT("Actor \"%s\" isn't referencing a valid UniqueId based on IAVVMResourceProvider::GetProviderUniqueId implementation."),
	                      *GetNameSafe(Outer)))
	{
		return;
	}

	// @gdemers get-set file from disk caching all inventory providers representation.
	const FStringView FileContent = UAVVMSaveGame::Static_GetSetFileContent(InventoryProviderPayloads, {});

	// @gdemers serialize runtime values so we can write to disk.
	const TArray<int32> NewDependencies = UInventoryUtils::GetRuntimeUniqueIds(Items);

	// @gdemers update provider Id entries.
	const FString DirtyFileContent = UInventoryUtils::ModifyInventoryProvider(FileContent.GetData(), TargetUniqueId, NewDependencies);

	// @gdemers : serialize new file content.
	UAVVMSaveGame::Static_Serialize(InventoryProviderPayloads, DirtyFileContent);
}

void UActorInventoryComponent::CheckBounds()
{
	TMap<int32/*StorageId*/, int32/*Count*/> OccupiedSlots;
	for (const UItemObject* Item : Items)
	{
		if (!IsValid(Item))
		{
			continue;
		}

		const int32 StorageId = Item->GetRuntimeStorageId();
		int32& OutCount = OccupiedSlots.FindOrAdd(StorageId);
		++OutCount;
	}

	bool bHasStorageReachMaxCapacity = true;
	for (auto& [StorageId, Count] : OccupiedSlots)
	{
		bHasStorageReachMaxCapacity &= UItemObjectUtils::HasStorageReachMaxCapacity(this, StorageId, Count);
		if (!bHasStorageReachMaxCapacity)
		{
			break;
		}
	}

	if (bHasStorageReachMaxCapacity)
	{
		ModifyRuntimeState(FGameplayTagContainer{TAG_INVENTORYSAMPLE_STORAGE_STATE_FULL}, {});
	}
	else
	{
		ModifyRuntimeState({}, FGameplayTagContainer{TAG_INVENTORYSAMPLE_STORAGE_STATE_FULL});
	}
}

void UActorInventoryComponent::OnNewActorStateBound(const TWeakObjectPtr<UItemObject> Item)
{
	if (!Item.IsValid())
	{
		return;
	}

	// @gdemers handle default equipping our primary weapon upon construction. it is safe to assume at this point
	// that our anim instance is linked to the owning character.
	const FGameplayTagContainer& SlotTags = Item->BP_GetItemSlotTags();
	if (!SlotTags.HasTagExact(TAG_INVENTORYSAMPLE_LOADOUT_SLOT_OFFENSIVE_PRIMARY))
	{
		return;
	}

	if (IsValid(NonReplicatedLoadout))
	{
		NonReplicatedLoadout->Cycle(SlotTags.First());
	}
}

void UActorInventoryComponent::OnRep_OnNonReplicatedLoadoutInit()
{
	if (IsValid(NonReplicatedLoadout))
	{
		NonReplicatedLoadout->Client_Init();
		NonReplicatedLoadout->HandleItemCollectionChanged(Items, {});
	}
}

void UActorInventoryComponent::OnOuterTagChanged(const FGameplayTagContainer& NewTags)
{
	const bool bShouldDrop = NewTags.HasAnyExact(OuterDropConditionTags);
	if (!bShouldDrop)
	{
		return;
	}

	const TArray<UItemObject*> PendingDropItems = Items.FilterByPredicate([Compare = FGameplayTagContainer{TAG_INVENTORYSAMPLE_ITEM_BEHAVIOUR_CAN_BE_DROPPED}](const UItemObject* Item)
	{
		return IsValid(Item) && Item->DoesBehaviourHasPartialMatch(Compare);
	});

	const TArray<UItemObject*> RandomSubset = UInventoryManagerSubsystem::Static_GetRandomItems(GetWorld(), GetTypedOuter<AActor>(), PendingDropItems);
	for (UItemObject* PendingDropItem : RandomSubset)
	{
		Drop(PendingDropItem);
	}
}

bool UActorInventoryUtils::CheckWeightOverflow(const UActorInventoryComponent* InventoryComponent,
											   const UItemObject* NewItemObject)
{
	if (!IsValid(InventoryComponent) || !IsValid(NewItemObject))
	{
		return true;
	}

	// TODO @gdemers retrieve ASC current Weight, and MaxWeight.
	// also retrieve the ItemActor weight, and compare to ensure we dont overflow.
	const auto* ASC = UAVVMAbilityUtils::GetAbilitySystemComponent(InventoryComponent->GetTypedOuter<AActor>());
	return false;
}
