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
#include "AttachmentActor.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AVVMCharacter.h"
#include "AVVMDoesActorSupportInstanceIdentifier.h"
#include "AVVMGameplayUtils.h"
#include "AVVMGameSession.h"
#include "AVVMLogger.h"
#include "AVVMToolkitUtils.h"
#include "TriggeringActor.h"
#include "WeaponSampleModule.h"
#include "Ability/AVVMAbilitySystemComponent.h"
#include "Ability/AVVMAbilityUtils.h"
#include "Backend/AVVMOnlineBackendUtils.h"
#include "Backend/AVVMOnlineEncodingUtils.h"
#include "Backend/AVVMOnlineInventory.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Net/UnrealNetwork.h"

AActor* FAttachmentSocketTargetingHelper::GetDesiredTypedInner(AActor* Src, AActor* Target) const
{
	if (!IsValid(Src) || !UAVVMToolkitUtils::IsNativeScriptInterfaceValid<const IAVVMResourceProvider>(Target))
	{
		return nullptr;
	}

	// @gdemers src (attachment) unique id defined in global table. Note : attachment shouldn't be considered
	// as resource provider. They are instanced from a resource provider which is different.
	const int32 SrcPhysicalGlobalId = UAVVMGameplayUtils::GetActorUniqueIdentifierByActor(Src);
	if (!ensureAlwaysMsgf(SrcPhysicalGlobalId != INDEX_NONE,
	                      TEXT("Actor \"%s\" isn't referencing a valid Class in the Actor Identifier Data Table."),
	                      *GetNameSafe(Src)))
	{
		return nullptr;
	}

	const int32 SrcInstancedId = IAVVMDoesActorSupportInstanceIdentifier::Execute_GetInstancedId(Src);
	if (!ensureAlwaysMsgf(SrcInstancedId != INDEX_NONE,
	                      TEXT("Actor \"%s\" isn't referencing a valid instanced id."),
	                      *GetNameSafe(Src)))
	{
		return nullptr;
	}

	// @gdemers target (character {FAVVMPlayerProfile::UniqueId}/or triggering actor) unique id.
	const int32 TargetUniqueId = IAVVMResourceProvider::Execute_GetProviderUniqueId(Target);
	if (!ensureAlwaysMsgf(TargetUniqueId != INDEX_NONE,
	                      TEXT("Actor \"%s\" isn't referencing a valid UniqueId based on IAVVMResourceProvider::GetProviderUniqueId implementation."),
	                      *GetNameSafe(Target)))
	{
		return nullptr;
	}

	TArray<int32> Dependencies{};

	const auto* Character = Cast<AAVVMCharacter>(Target);
	if (IsValid(Character))
	{
		// @gdemers retrieve all the items within the player inventory.
		// IMPORTANT - this is our regular bit encoding scheme with reference to the relationship bitmask.
		TArray<int32> PrivateItemIds = AAVVMGameSession::Static_GetPlayerInventoryItems(Character, TargetUniqueId);
		PrivateItemIds.RemoveAll([SearchId = SrcPhysicalGlobalId, SearchInstancedId = SrcInstancedId](const int32 NewPrivateItemId)
		{
			const int32 RelationshipBitmask = UAVVMOnlineEncodingUtils::DecodeInt32(NewPrivateItemId, GET_ELEMENT_RELATIONSHIP_BIT_RANGE, GET_ELEMENT_RELATIONSHIP_RSHIFT);
			const bool bDependOnCharacter = (false == !!RelationshipBitmask)/*storage*/ || (true == !!(RelationshipBitmask & FILTER_CHARACTER_RELATIONSHIP_BIT)/*reference character ownership*/);
			const bool bDoesShareSrcPhysicalGlobalId = (false == (UAVVMOnlineInventoryUtils::GetPhysicalGlobalId(NewPrivateItemId) ^ SearchId));
			const int32 OtherInstancedId = UAVVMOnlineEncodingUtils::DecodeInt32(NewPrivateItemId, GET_ELEMENT_INSTANCED_ID_BIT_RANGE, GET_ELEMENT_INSTANCED_ID_RSHIFT);
			return (false == bDependOnCharacter) || (false == bDoesShareSrcPhysicalGlobalId) || (true == !!(SearchInstancedId ^ OtherInstancedId)/*XOR 0 on equality, 1 on inequality*/);
		});

		if (!PrivateItemIds.IsEmpty())
		{
			return Target;
		}
		
		// @gdemers we need to validate that the parent we are looking for hasnt been created yet.
		TArray<AActor*> OutChildren;
		Target->GetAttachedActors(OutChildren, false);

		OutChildren = OutChildren.FilterByPredicate([](const AActor* Child)
		{
			return IsValid(Child) && Child->IsA<ATriggeringActor>();
		});

		for (AActor* Child : OutChildren)
		{
			// @gdemers recursively search for parent that are already spawned, and may own the current attachment.
			AActor* SearchResult = FAttachmentSocketTargetingHelper::GetDesiredTypedInner(Src, Child);
			if (IsValid(SearchResult))
			{
				return SearchResult;
			}
		}

		return nullptr;
	}
	else
	{
		const auto* TriggeringActor = Cast<ATriggeringActor>(Target);
		if (!IsValid(TriggeringActor))
		{
			return nullptr;
		}

		// @gdemers retrieve the inventory dependency graph, and lookup for our attachment.
		Dependencies = UAVVMOnlineBackendUtils::GetElementDependencies(TriggeringActor,
		                                                               TargetUniqueId/*ProviderId of target is the PhysicalGlobalId*/,
		                                                               ATriggeringActor::GetTriggeringActorDataResolverHelper());

		Dependencies.RemoveAll([SearchVirtualGlobalId = (SrcPhysicalGlobalId - GET_ATTACHMENT_PHYSICAL_ADDRESSING_OFFSET), SearchInstancedId = SrcInstancedId](const int32 NewPrivateItemId)
		{
			const int32 OtherVirtualGlobalId = UAVVMOnlineEncodingUtils::DecodeInt32(NewPrivateItemId, GET_ATTACHMENT_LOOKUP_VIRTUAL_GLOBAL_ID_BIT_RANGE, GET_ATTACHMENT_LOOKUP_VIRTUAL_GLOBAL_ID_RSHIFT);
			const int32 OtherInstancedId = UAVVMOnlineEncodingUtils::DecodeInt32(NewPrivateItemId, GET_ATTACHMENT_LOOKUP_INSTANCED_ID_BIT_RANGE, GET_ATTACHMENT_LOOKUP_INSTANCED_ID_RSHIFT);
			return (true == !!(SearchVirtualGlobalId ^ OtherVirtualGlobalId)) || (true == !!(SearchInstancedId ^ OtherInstancedId)/*XOR 0 on equality, 1 on inequality*/);
		});

		return !Dependencies.IsEmpty() ? Target : nullptr;
	}
}

AAttachmentActor::AAttachmentActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// @gdemers if tick is required, start an AbilityTask_Tick, and kill the process on completion.
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bAllowTickBatching = false;
	PrimaryActorTick.bAllowTickOnDedicatedServer = false;
	SetReplicateMovement(true);
	bNetUseOwnerRelevancy = true;
	bReplicates = true;
}

void AAttachmentActor::BeginPlay()
{
	Super::BeginPlay();

	auto* Outer = GetOwner();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogWeaponSample,
	                this,
	                Outer,
	                TEXT("Adding %s."),
	                *GetNameSafe(AAttachmentActor::StaticClass()));

	OwningOuter = Outer;
	
#if WITH_SERVER_CODE
	if (HasAuthority())
	{
		if (GetAttachmentActorSparseData(EGetSparseClassDataMethod::ArchetypeIfNull)->bShouldSwapGameplayEffectOnBeginPlay)
		{
			Server_SwapGameplayEffect(true);
		}
	}
#endif
}

void AAttachmentActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	const AActor* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogWeaponSample,
	                this,
	                Outer,
	                TEXT("Removing %s."),
	                *GetNameSafe(AAttachmentActor::StaticClass()));

#if WITH_SERVER_CODE
	if (HasAuthority())
	{
		// @gdemers unbind gameplay effect from owning outer.
		UnRegisterGameplayEffect();
	}
#endif

	IAVVMDoesActorSupportDeferredSocketParenting::Execute_Detach(this);
}

void AAttachmentActor::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;

	// @gdemers the only thing required for replication here!
	DOREPLIFETIME_WITH_PARAMS_FAST(AAttachmentActor, OwnedAttributeSet, Params);
}

#if WITH_EDITOR
void AAttachmentActor::MoveDataToSparseClassDataStruct() const
{
	// make sure we don't overwrite the sparse data if it has been saved already
	UBlueprintGeneratedClass* BPClass = Cast<UBlueprintGeneratedClass>(GetClass());
	if (BPClass == nullptr || BPClass->bIsSparseClassDataSerializable == true)
	{
		return;
	}

	Super::MoveDataToSparseClassDataStruct();

#if WITH_EDITORONLY_DATA
	// Unreal Header Tool (UHT) will create GetMySparseClassData automatically.
	FAttachmentActorSparseData* SparseClassData = GetMutableAttachmentActorSparseData();

	// Modify these lines to include all Sparse Class Data properties.
	SparseClassData->LinkedAnimInstanceClass = LinkedAnimInstanceClass_DEPRECATED;
	SparseClassData->SocketName = SocketName_DEPRECATED;
#endif // WITH_EDITORONLY_DATA
}
#endif

UAbilitySystemComponent* AAttachmentActor::GetAbilitySystemComponent() const
{
	return UAVVMAbilityUtils::GetAbilitySystemComponent(OwningOuter.Get());
}

const UAttributeSet* AAttachmentActor::GetAttributeSet_Implementation() const
{
	return OwnedAttributeSet;
}

void AAttachmentActor::SetAttributeSet_Implementation(const UAttributeSet* NewAttributeSet)
{
	MARK_PROPERTY_DIRTY_FROM_NAME(ATriggeringActor, OwnedAttributeSet, this);
	OwnedAttributeSet = NewAttributeSet;
}

TInstancedStruct<FAVVMSocketTargetingHelper> AAttachmentActor::GetSocketHelper_Implementation() const
{
	return FAVVMSocketTargetingHelper::Make<FAttachmentSocketTargetingHelper>();
}

void AAttachmentActor::DeferredSocketParenting_Implementation(const FAVVMSocketTargetingDeferralContextArgs& ContextArgs)
{
	AActor* Parent = ContextArgs.Parent.Get();
	if (!IsValid(Parent))
	{
		return;
	}

	// @gdemers retrieve socket deferral interface from current parent.
	auto SocketDeferral = TScriptInterface<IAVVMSocketProcessHandler>(Parent);
	if (!(SocketDeferral.GetInterface() != nullptr && IsValid(SocketDeferral.GetObject())))
	{
		// @gdemers IMPORTANT : During our first traversal, the received context will reference the AVVMCharacter, but on deferred attempts,
		// the parent type may reference a ATriggeringActor which will not implement the interface UAVVMSocketProcessHandler.
		// IMPORTANT : ONLY the AVVMCharacter should orchestrate the socketing process.
		SocketDeferral = Cast<UObject>(Parent->GetImplementingOuterObject(UAVVMSocketProcessHandler::StaticClass()));
	}

	const bool bDoesImplement = UAVVMToolkitUtils::IsNativeScriptInterfaceValid(SocketDeferral);
	if (!ensureAlwaysMsgf(bDoesImplement,
	                      TEXT("Dest actor doesn't implement the required interface")))
	{
		return;
	}

	IAVVMSocketProcessHandler::FOnNewSocketParentAvailableDelegate::FDelegate Callback;
	Callback.BindUObject(this, &AAttachmentActor::OnSocketParentingDeferred, ContextArgs);
	DeferredSocketParentingDelegateHandle = SocketDeferral->OnNewSocketParentAvailableDelegate_Add(Callback);
}

void AAttachmentActor::Attach_Implementation(AActor* Target, const FGameplayTag& NewItemAttachmentSlotTag, const FName NewSocketName)
{
	if (!ensureAlwaysMsgf(IsValid(Target), TEXT("Invalid Parent!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogWeaponSample,
	                this,
	                Target,
	                TEXT("Root Parent used to attach at socket name %s."),
	                *NewSocketName.ToString());
	
	// @gdemers Actor creation should invoke begin play ONLY upon attaching,
	// and not on creation.
	Rename(nullptr, Target);
	if (!IsActorInitialized())
	{
		FinishSpawning(GetTransform());
	}

	// @gdemers detach actor from root
	IAVVMDoesActorSupportDeferredSocketParenting::Execute_Detach(this);

	// @gdemers attach actor to root, and update OwningOuter
	ensureAlwaysMsgf(AttachToActor(Target, FAttachmentTransformRules::KeepRelativeTransform, NewSocketName), TEXT("Failed to find socket target."));
	OwningOuter = Target;

	// @gdemers bind animation, and attribute set with new owning outer
	IAVVMDoesActorSupportStateBinding::Execute_Bind(this);

	const bool bShouldNotifyWhenAttachingActor = Target->Implements<UAVVMDoesActorSupportOnAttachmentNotify>();
	if (bShouldNotifyWhenAttachingActor && ensureAlwaysMsgf(NewItemAttachmentSlotTag.IsValid(),
	                                                        TEXT("Attachment Tag invalid. Please review asset setup.")))
	{
		OwningSocketSlotTag = NewItemAttachmentSlotTag;

		const auto Observer = TScriptInterface<const IAVVMDoesActorSupportOnAttachmentNotify>(Target);
		Observer->NotifyOnNewSocketAttached(NewItemAttachmentSlotTag, this);
	}
	
	// @gdemers notify loadout system to attempt default equipping ourself if we are targeting the correct slot.
	NotifyOnNewActorStateBound();
}

void AAttachmentActor::Detach_Implementation()
{
	const AActor* Outer = OwningOuter.Get();
	if (!IsValid(Outer))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogWeaponSample,
	                this,
	                Outer,
	                TEXT("Target for detach."));

	DetachFromActor(FDetachmentTransformRules::KeepRelativeTransform);
	IAVVMDoesActorSupportStateBinding::Execute_Unbind(this);

	const bool bShouldNotifyWhenDetachingActor = Outer->Implements<UAVVMDoesActorSupportOnAttachmentNotify>();
	if (bShouldNotifyWhenDetachingActor && OwningSocketSlotTag.IsValid()/*may be invalid due to multiple call to detach*/)
	{
		const auto Observer = TScriptInterface<const IAVVMDoesActorSupportOnAttachmentNotify>(Outer);
		Observer->NotifyOnNewSocketDetached(OwningSocketSlotTag);
	}
}

void AAttachmentActor::Bind_Implementation()
{
	const AActor* Outer = OwningOuter.Get();
	if (!IsValid(Outer))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogWeaponSample,
	                this,
	                Outer,
	                TEXT("Bind to Target."));

#if WITH_SERVER_CODE
	if (HasAuthority())
	{
		// @gdemers Unregister/Register gameplay effect from owner.
		Server_SwapGameplayEffect(true);
		
		// @gdemers attempt registering AttributeSet with ASC. may fail but thats alright! the inventory system handle that case.
		auto* ASC = Cast<UAVVMAbilitySystemComponent>(GetAbilitySystemComponent());
		if (IsValid(ASC))
		{
			ASC->RegisterAttributeSet(OwnedAttributeSet, this);
		}
	}
#endif

	// @gdemers allow linking anim instance to driving anim instance.
	auto* TargetSkeletalMeshComponent = Outer->GetComponentByClass<USkeletalMeshComponent>();
	if (IsValid(TargetSkeletalMeshComponent))
	{
		TargetSkeletalMeshComponent->LinkAnimClassLayers(GetLinkedAnimInstanceClass());
	}
}

void AAttachmentActor::Unbind_Implementation()
{
	const AActor* Outer = OwningOuter.Get();
	if (!IsValid(Outer))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogWeaponSample,
	                this,
	                Outer,
	                TEXT("Unbind Target."));

#if WITH_SERVER_CODE
	if (HasAuthority())
	{
		// @gdemers Unregister gameplay effect from owner.
		Server_SwapGameplayEffect(false);
		
		// @gdemers clear AttributeSet provided by this attachment.
		auto* ASC = Cast<UAVVMAbilitySystemComponent>(GetAbilitySystemComponent());
		if (IsValid(ASC))
		{
			ASC->UnRegisterAttributeSet(this);
		}
	}
#endif

	// @gdemers allow unlinking anim instance from driving anim instance.
	auto* TargetSkeletalMeshComponent = Outer->GetComponentByClass<USkeletalMeshComponent>();
	if (IsValid(TargetSkeletalMeshComponent))
	{
		TargetSkeletalMeshComponent->UnlinkAnimClassLayers(GetLinkedAnimInstanceClass());
	}
}

void AAttachmentActor::Restart_Implementation()
{
	AVVM_LOGGER_LOG(LogWeaponSample,
					this,
					this,
					TEXT("Restart animation"));
}

void AAttachmentActor::Pause_Implementation()
{
	AVVM_LOGGER_LOG(LogWeaponSample,
					this,
					this,
					TEXT("Pause animation"));
}

void AAttachmentActor::Resume_Implementation()
{
	AVVM_LOGGER_LOG(LogWeaponSample,
					this,
					this,
					TEXT("Resume animation"));
}

void AAttachmentActor::Flush_Implementation()
{
	AVVM_LOGGER_LOG(LogWeaponSample,
					this,
					this,
					TEXT("Flush animation"));
}

void AAttachmentActor::OnSocketParentingDeferred(AActor* Parent,
                                                 AActor* Target,
                                                 const FAVVMSocketTargetingDeferralContextArgs ContextArgs)
{
	auto SocketDeferral = TScriptInterface<IAVVMSocketProcessHandler>(Parent);

	const bool bDoesImplement = UAVVMToolkitUtils::IsNativeScriptInterfaceValid(SocketDeferral);
	if (!ensureAlwaysMsgf(bDoesImplement,
	                      TEXT("Dest actor doesn't implement the required interface")))
	{
		return;
	}

	// @gdemers we have to update our target from the old context.
	FAVVMSocketTargetingDeferralContextArgs RecursiveContextArgs = ContextArgs;
	RecursiveContextArgs.Parent = Target;

	SocketDeferral->OnNewSocketParentAvailableDelegate_Remove(DeferredSocketParentingDelegateHandle);
	const bool bIsRooted = FAVVMSocketTargetingHelper::Static_AttachToActorAsync(this, RecursiveContextArgs);
	if (!bIsRooted)
	{
		return;
	}

	// @gdemers Initialized the AttributeSet for the first time based on deferred socketing.
	auto* ASC = Cast<UAVVMAbilitySystemComponent>(GetAbilitySystemComponent());
	if (ensureAlwaysMsgf(IsValid(ASC),
	                     TEXT("New OwningOuter doesn't own a valid ASC.")))
	{
		ASC->SetupAttributeSet(RecursiveContextArgs.SrcAttributeSetSoftObjectPath, Target);
	}
}

void AAttachmentActor::RegisterGameplayEffect()
{
	if (StreamableHandle.IsValid())
	{
		return;
	}

	// @gdemers IMPORTANT : we are not passing through the AVVMResourceManagerComponent here to async load the GameplayAbility class.
	// Doing so would prevent caching of the Ability and removal of it during context switching of triggering actors. (i.e during weapon switch, etc...)
	FStreamableDelegate Callback{};
	Callback.BindUObject(this, &AAttachmentActor::OnAttachmentGameplayEffectClassAcquired);
	StreamableHandle = UAssetManager::Get().LoadAssetList({GetAttachmentGameplayEffectClass().ToSoftObjectPath()}, Callback);
}

void AAttachmentActor::UnRegisterGameplayEffect()
{
	if (ActiveGameplayEffectHandles.IsEmpty())
	{
		return;
	}

	auto* ASC = UAVVMAbilityUtils::GetAbilitySystemComponent(OwningOuter.Get());
	if (!IsValid(ASC))
	{
		return;
	}

	for (const auto& Handle : ActiveGameplayEffectHandles)
	{
		ASC->RemoveActiveGameplayEffect(Handle);
	}

	ActiveGameplayEffectHandles.Reset();
	StreamableHandle.Reset();
}

void AAttachmentActor::OnAttachmentGameplayEffectClassAcquired()
{
	auto* ASC = UAVVMAbilityUtils::GetAbilitySystemComponent(OwningOuter.Get());
	if (!StreamableHandle.IsValid() || !ensureAlwaysMsgf(IsValid(ASC),
	                                                     TEXT("Owning Outer missing valid ASC.")))
	{
		return;
	}

	TArray<UObject*> OutStreamableAssets;
	StreamableHandle->GetLoadedAssets(OutStreamableAssets);

	for (auto* OutStreamableAsset : OutStreamableAssets)
	{
		auto* NewGameplayEffectClass = Cast<UClass>(OutStreamableAsset);
		if (!IsValid(NewGameplayEffectClass))
		{
			return;
		}

		AActor* NonConstOuter = const_cast<AActor*>(OwningOuter.Get());
		const FGameplayEffectSpecHandle GESpecHandle = UAbilitySystemBlueprintLibrary::MakeSpecHandleByClass(NewGameplayEffectClass, NonConstOuter, NonConstOuter, 1);
		ActiveGameplayEffectHandles.Add(ASC->BP_ApplyGameplayEffectSpecToSelf(GESpecHandle));
	}
}

void AAttachmentActor::Server_SwapGameplayEffect_Implementation(const bool bIsActive)
{
	UnRegisterGameplayEffect();

	if (bIsActive)
	{
		RegisterGameplayEffect();
	}
}

FGameplayTag AAttachmentActor::GetConditionalAttachmentSlotTag() const
{
	const bool bResult = GetAttachmentActorSparseData(EGetSparseClassDataMethod::ArchetypeIfNull)->bDoesAllowDefiningAttachmentSlotTag;
	return bResult ? GetAttachmentSlotTag() : FGameplayTag::EmptyTag;
}

FName AAttachmentActor::GetConditionalSocketName() const
{
	const bool bResult = GetAttachmentActorSparseData(EGetSparseClassDataMethod::ArchetypeIfNull)->bDoesAllowDefiningSocketName;
	return bResult ? GetSocketName() : NAME_None;
}
