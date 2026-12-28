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
#include "InventorySettings.h"
#include "ItemObject.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "Resources/AVVMResourceManagerComponent.h"

APickupActor::APickupActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ResourceManagerComponent = ObjectInitializer.CreateDefaultSubobject<UAVVMResourceManagerComponent>(this, TEXT("ResourceManagerComponent"));
	InventoryComponent = ObjectInitializer.CreateDefaultSubobject<UActorInventoryComponent>(this, TEXT("InventoryComponent"));

	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bAllowTickBatching = false;
	PrimaryActorTick.bAllowTickOnDedicatedServer = false;
	SetReplicateMovement(true);
	bReplicates = true;
}

void APickupActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;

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

void APickupActor::Setup(UItemObject* NewItemObject)
{
	if (IsValid(NewItemObject))
	{
		// @gdemers reparent our item outer chain to 'this' actor so we can handle
		// the actor destruction case using it.
		NewItemObject->Rename(nullptr, this);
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

EItemSrcType APickupActor::GetItemSrcType_Implementation() const
{
	return EItemSrcType::Static;
}

bool APickupActor::DoesSupportSpawnOnLoad_Implementation() const
{
	return true;
}

bool APickupActor::IsItemEquipped_Implementation(const UItemObject* NewItem) const
{
	return true;
}

bool APickupActor::ShouldProviderEnforceVisibility_Implementation() const
{
	return true;
}
