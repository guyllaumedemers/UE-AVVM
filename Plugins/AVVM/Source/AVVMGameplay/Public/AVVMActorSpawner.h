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

#include "AVVMDoesActorSupportSpawningEditorActor.h"
#include "GameFramework/Actor.h"
#include "Resources/AVVMResourceProvider.h"

#include "AVVMActorSpawner.generated.h"

struct FStreamableHandle;
class UAVVMResourceManagerComponent;

#if WITH_EDITORONLY_DATA
class USkeletalMeshComponent;
class UStaticMeshComponent;
#endif

/**
 *	Class description:
 *	
 *	AAVVMActorSpawner is a Generic Actor class that spawn an actor type during gameplay using the referenced RegistryId.
 *	
 *	This type modularity allow cross plugin referencing of Actor type via the RegistryId mapping, and placement of preview actors in level without triggering serialization issue with external actor type.
 *	Support for static/skeletal mesh preview is possible by adding overrides reference in the UAVVMActorDefinitionDataAsset. 
 */
UCLASS(NotBlueprintable)
class AVVMGAMEPLAY_API AAVVMActorSpawner final : public AActor,
                                                 public IAVVMDoesActorSupportSpawningEditorActor,
                                                 public IAVVMResourceProvider
{
	GENERATED_BODY()

public:
	AAVVMActorSpawner(const FObjectInitializer& ObjectInitializer);
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// IAVVMDoesActorSupportSpawningEditorActor
	virtual bool TryLoadActorPreviewInEditor_Implementation(const TArray<FSoftObjectPath>& StaticMeshSoftObjectPaths, const TArray<FSoftObjectPath>& SkeletalMeshSoftObjectPaths) override;
	virtual bool TryLoadActorClassInEditor_Implementation(const TArray<FSoftObjectPath>& SoftObjectPaths) override;

	// IAVVMResourceProvider
	virtual UAVVMResourceManagerComponent* GetResourceManagerComponent_Implementation() const override;

protected:
	const FDataRegistryId& GetOnConstructionRegistryId() const;

#if WITH_EDITORONLY_DATA
	UFUNCTION(CallInEditor, Category="Designers")
	void RefreshPreview();

	bool SetPreviewActor(const UObject* MeshObject, const FTransform& RelativeTransform);
#endif

	bool SetGameActor(const UClass* ActorClass, const FTransform& RelativeTransform);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Designers", meta=(ItemStruct="AVVMActorDefinitionDataTableRow"))
	FDataRegistryId RegistryId_PickupActor{};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Designers", meta=(ItemStruct="AVVMActorDefinitionDataTableRow"))
	FDataRegistryId RegistryId_PreviewItemActor{};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Designers")
	FTransform RelativeTransform_SpawnedActor{FTransform::Identity};

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UAVVMResourceManagerComponent> ResourceManagerComponent{nullptr};

#if WITH_EDITORONLY_DATA
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<USkeletalMeshComponent> Preview_SkeletalMeshComponent{nullptr};

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UStaticMeshComponent> Preview_StaticMeshComponent{nullptr};
#endif

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> SpawnedActors{};

	TSharedPtr<FStreamableHandle> StreamableHandle{nullptr};
	FTimerHandle TimerHandle_DeferredOnConstructScript{};
};
