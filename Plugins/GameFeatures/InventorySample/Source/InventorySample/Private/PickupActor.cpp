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
#include "PickupActor.h"

#include "ActorInventoryComponent.h"
#include "AVVMGameplayUtils.h"
#include "AVVMLogger.h"
#include "InventoryProvider.h"
#include "InventorySampleModule.h"
#include "InventorySettings.h"
#include "ItemObject.h"
#include "Data/AVVMHandshakePayload.h"
#include "Data/ItemDefinitionDataAsset.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "Resources/AVVMResourceManagerComponent.h"

APickupActor::APickupActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ResourceManagerComponent = ObjectInitializer.CreateDefaultSubobject<UAVVMResourceManagerComponent>(this, TEXT("ResourceManagerComponent"));

	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bAllowTickBatching = false;
	PrimaryActorTick.bAllowTickOnDedicatedServer = false;
	SetReplicateMovement(true);
	bReplicates = true;
	bReplicateUsingRegisteredSubObjectList = true;
}

void APickupActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;

	DOREPLIFETIME_WITH_PARAMS_FAST(APickupActor, ComponentStateTags, Params);
	DOREPLIFETIME_WITH_PARAMS_FAST(APickupActor, ItemObject, Params);
}

void APickupActor::BeginPlay()
{
	Super::BeginPlay();
}

void APickupActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);
}

void APickupActor::Destroyed()
{
	Super::Destroyed();

	TArray<AActor*> AttachedActors{};
	GetAttachedActors(AttachedActors);

	// @gdmers destroying an actor doesnt destroy child attachment, it only detachs them
	// from the destroyed actor. We need to enforce destroying all child here!
	for (auto Iterator = AttachedActors.CreateIterator(); Iterator; ++Iterator)
	{
		if (IsValid(*Iterator))
		{
			(*Iterator)->Destroy();
		}
	}
}

void APickupActor::SetupItemObjects(const TArray<UObject*>& ItemDefinitionAssets)
{
	// @gdemers adding a hard limit for how many reference to a UItemObject a
	// PickupActor can own until required otherwise.
	if (ItemDefinitionAssets.IsEmpty() || !ensureAlwaysMsgf((ItemDefinitionAssets.Num() == 1),
	                                                        TEXT("Attempting to load multiple UItemObject onto APickupActor.")))
	{
		return;
	}

	const auto* ItemAsset = Cast<UItemDefinitionDataAsset>(ItemDefinitionAssets[0]);
	if (!IsValid(ItemAsset))
	{
		return;
	}

	if (!ItemAsset->CanAccessItem(ComponentStateTags, ComponentStateTags))
	{
		AVVM_LOGGER_LOG(LogInventorySample,
		                this,
		                this,
		                TEXT("Failed to meet %s Requirements."),
		                *GetNameSafe(ItemAsset));

		return;
	}

	AVVM_LOGGER_LOG(LogInventorySample,
	                this,
	                this,
	                TEXT("%s pending request queued."),
	                *GetNameSafe(ItemAsset));

	FStreamableDelegate Callback{};
	Callback.BindUObject(this, &APickupActor::OnItemsRetrieved);
	StreamableHandle = UAssetManager::Get().LoadAssetList({ItemAsset->GetItemObjectClass().ToSoftObjectPath()}, Callback);
}

void APickupActor::SetupItemActors(const TArray<UObject*>& ActorDefinitionAssets)
{
	if (!ensureAlwaysMsgf(!ActorDefinitionAssets.IsEmpty(),
	                      TEXT("Attempting to load invalid Item set on Outer \"%s\"."),
	                      *GetNameSafe(this)))
	{
		return;
	}

	// @gdemers adding a hard limit for how many reference to a UItemObject a
	// PickupActor can own until required otherwise.
	if (ActorDefinitionAssets.IsEmpty() || !ensureAlwaysMsgf((ActorDefinitionAssets.Num() == 1),
	                                                         TEXT("Attempting to load multiple UItemObject onto APickupActor.")))
	{
		return;
	}

	if (ensureAlwaysMsgf(IsValid(ItemObject), TEXT("Failed to access cached UItemObject.")))
	{
		FOnRequestItemActorClassComplete Callback;
		Callback.BindDynamic(this, &APickupActor::OnItemActorClassRetrieved);
		ItemObject->GetItemActorClassAsync(ActorDefinitionAssets[0], Callback);
	}
}

void APickupActor::Setup(UItemObject* NewItemObject)
{
	if (IsValid(ItemObject))
	{
		RemoveReplicatedSubObject(ItemObject);
	}

	if (IsValid(NewItemObject))
	{
		// @gdemers reparent our item outer chain to 'this' actor so we can handle
		// the actor destruction case using it.
		NewItemObject->Rename(nullptr, this);
		AddReplicatedSubObject(NewItemObject);
	}

	MARK_PROPERTY_DIRTY_FROM_NAME(APickupActor, ItemObject, this);
	ItemObject = NewItemObject;
}

FDataRegistryId APickupActor::GetRegistryIdPermutation_Implementation(const FDataRegistryId& RegistryId) const
{
	FString ModifiedString = RegistryId.ItemName.ToString().Replace(TEXT("ItemActor"), TEXT("ItemObject"));
	return FDataRegistryId{UInventorySettings::GetItemRegistryType(), FName(MoveTemp(ModifiedString))};
}

UAVVMResourceManagerComponent* APickupActor::GetResourceManagerComponent_Implementation() const
{
	return ResourceManagerComponent;
}

void APickupActor::OnItemsRetrieved()
{
	if (!StreamableHandle.IsValid())
	{
		return;
	}

	TArray<UObject*> OutStreamableAssets{};
	StreamableHandle->GetLoadedAssets(OutStreamableAssets);

	// @gdemers adding a hard limit for how many reference to a UItemObject a
	// PickupActor can own until required otherwise.
	if (OutStreamableAssets.IsEmpty() || !ensureAlwaysMsgf((OutStreamableAssets.Num() == 1),
	                                                       TEXT("Attempting to load multiple UItemObject onto APickupActor.")))
	{
		return;
	}

	const auto* ItemObjectClass = Cast<UClass>(OutStreamableAssets[0]);
	if (!IsValid(ItemObjectClass))
	{
		return;
	}

	Setup(NewObject<UItemObject>(this, ItemObjectClass));
	if (IsValid(ItemObject) && IsValid(ResourceManagerComponent))
	{
		ResourceManagerComponent->RequestAsyncLoading(ItemObject->GetItemActorId(), {});
	}
}

void APickupActor::OnItemActorClassRetrieved(const UClass* NewActorClass,
                                             const FSoftObjectPath& NewActorAttributeSetSoftObjectPath,
                                             UItemObject* NewItemObject)
{
	FItemActorSpawnContextArgs Params;
	Params.ActorClass = NewActorClass;
	Params.AttributeSetSoftObjectPath = NewActorAttributeSetSoftObjectPath;
	Params.Outer = this;
	
	// @gdemers handle actor creation.
	AActor* ItemActor = NewItemObject->SpawnActor(Params);
	if (ensureAlwaysMsgf(IsValid(ItemActor), TEXT("World Failed to create Item Actor!")))
	{
		ItemActor->FinishSpawning(FTransform::Identity);
		ItemActor->AttachToActor(this, FAttachmentTransformRules::SnapToTargetIncludingScale);
	}
}

void APickupActor::OnItemPickedUp(const FInstancedStruct& HandshakePayload) const
{
	const auto* Payload = HandshakePayload.GetPtr<FAVVMHandshakePayload>();
	if (!ensureAlwaysMsgf(Payload != nullptr, TEXT("Failed to cast to proper payload type.")))
	{
		return;
	}

	const auto* PlayerState = Cast<APlayerState>(Payload->Target);
	if (!ensureAlwaysMsgf(IsValid(PlayerState), TEXT("Failed to cast to player state.")))
	{
		return;
	}

	auto* InventoryComponent = IInventoryProvider::Execute_GetInventoryComponent(PlayerState->GetPawn());
	if (ensureAlwaysMsgf(IsValid(InventoryComponent), TEXT("Failed to retrieve valid inventory component.")))
	{
		InventoryComponent->Pickup(ItemObject);
	}
}
