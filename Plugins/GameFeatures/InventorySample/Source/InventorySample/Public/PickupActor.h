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
#include "AVVMModularActor.h"
#include "GameplayTagContainer.h"
#include "Resources/AVVMResourceProvider.h"

#include "PickupActor.generated.h"

struct FInstancedStruct;
struct FStreamableHandle;
class UAVVMResourceManagerComponent;
class UItemObject;

/**
 *	Class description:
 *	
 *	APickupActor is a World actor that gets spawned when dropping items from the ActorInventoryComponent system.
 *	Note : Pickup actor generated from drop action may simulate physics, or display visuals on client.
 */
UCLASS(Abstract)
class INVENTORYSAMPLE_API APickupActor final : public AAVVMModularActor,
                                               public IAVVMDoesActorSupportRegistryIdPermutation,
                                               public IAVVMResourceProvider
{
	GENERATED_BODY()

public:
	APickupActor(const FObjectInitializer& ObjectInitializer);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Destroyed() override;
	void SetupItemObjects(const TArray<UObject*>& ItemDefinitionAssets);
	void SetupItemActors(const TArray<UObject*>& ActorDefinitionAssets);
	void Setup(UItemObject* NewItemObject);

	// IAVVMDoesActorSupportRegistryIdPermutation
	virtual FDataRegistryId GetRegistryIdPermutation_Implementation(const FDataRegistryId& RegistryId) const override;

	// IAVVMResourceProvider
	virtual UAVVMResourceManagerComponent* GetResourceManagerComponent_Implementation() const override;

protected:
	UFUNCTION()
	void OnItemsRetrieved();

	UFUNCTION()
	void OnItemActorClassRetrieved(const UClass* NewActorClass,
	                               const FSoftObjectPath& NewActorAttributeSetSoftObjectPath,
	                               UItemObject* NewItemObject);

	UFUNCTION(BlueprintCallable)
	void OnItemPickedUp(const FInstancedStruct& HandshakePayload) const;
	
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UAVVMResourceManagerComponent> ResourceManagerComponent{nullptr};

	UPROPERTY(Transient, BlueprintReadOnly, Replicated, meta=(ToolTip="GameplayTagContainer that define the state of the Outer Actor. Example : InTutorial, Pre-BossFight-X, etc..."))
	FGameplayTagContainer ComponentStateTags{FGameplayTagContainer::EmptyContainer};

	UPROPERTY(Transient, BlueprintReadOnly, Replicated)
	TObjectPtr<UItemObject> ItemObject = nullptr;
	
	TSharedPtr<FStreamableHandle> StreamableHandle{nullptr};
};
