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
#pragma once

#include "CoreMinimal.h"

#include "AVVMDoesActorSupportRegistryIdPermutation.h"
#include "InventoryProvider.h"
#include "GameFramework/Actor.h"
#include "Resources/AVVMResourceProvider.h"

#include "PickupActor.generated.h"

class UActorInventoryComponent;
class UAVVMResourceManagerComponent;
class UItemObject;

/**
 *	Class description:
 *	
 *	APickupActor is a World actor that gets spawned when dropping items from the ActorInventoryComponent system.
 *	Note : Pickup actor generated from drop action may simulate physics, or display visuals on client.
 */
UCLASS()
class INVENTORYSAMPLE_API APickupActor final : public AActor,
                                               public IAVVMDoesActorSupportRegistryIdPermutation,
                                               public IAVVMResourceProvider,
                                               public IInventoryProvider
{
	GENERATED_BODY()

public:
	APickupActor(const FObjectInitializer& ObjectInitializer);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void Setup(UItemObject* NewItemObject);
	
	// IAVVMDoesActorSupportRegistryIdPermutation
	virtual FDataRegistryId GetRegistryIdPermutation_Implementation(const FDataRegistryId& RegistryId) const override;

	// IAVVMResourceProvider
	virtual UAVVMResourceManagerComponent* GetResourceManagerComponent_Implementation() const override;
	
	// IInventoryProvider
	virtual EItemSrcType GetItemSrcType_Implementation() const override;
	virtual bool DoesSupportSpawnOnLoad_Implementation() const override;
	virtual bool IsItemEquipped_Implementation(const UItemObject* NewItem) const override;
	virtual bool ShouldProviderEnforceVisibility_Implementation() const override;

protected:
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UAVVMResourceManagerComponent> ResourceManagerComponent{nullptr};

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UActorInventoryComponent> InventoryComponent{nullptr};

	// TODO @gdemers we may want to drive the cached object purely via the inventory component, and prevent
	// replicating twice the same ptr.
	UPROPERTY(Transient, BlueprintReadOnly, Replicated)
	TObjectPtr<UItemObject> ItemObject = nullptr;
};
