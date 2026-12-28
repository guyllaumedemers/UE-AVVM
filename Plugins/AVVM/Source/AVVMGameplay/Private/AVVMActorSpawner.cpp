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
#include "AVVMActorSpawner.h"

#include "DataRegistrySubsystem.h"
#include "TimerManager.h"
#if WITH_EDITORONLY_DATA
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#endif
#include "AVVMDoesActorSupportRegistryIdPermutation.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Resources/AVVMResourceManagerComponent.h"
#include "UObject/ObjectSaveContext.h"

AAVVMActorSpawner::AAVVMActorSpawner(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ResourceManagerComponent = ObjectInitializer.CreateDefaultSubobject<UAVVMResourceManagerComponent>(this, TEXT("ResourceManagerComponent"));

#if WITH_EDITORONLY_DATA
	Preview_SkeletalMeshComponent = ObjectInitializer.CreateDefaultSubobject<USkeletalMeshComponent>(this, TEXT("Preview_SkeletalMeshComponent"));
	Preview_SkeletalMeshComponent->SetupAttachment(GetRootComponent());
	Preview_SkeletalMeshComponent->PrimaryComponentTick.bCanEverTick = false;
	Preview_SkeletalMeshComponent->PrimaryComponentTick.bStartWithTickEnabled = false;
	Preview_SkeletalMeshComponent->PrimaryComponentTick.bAllowTickBatching = false;
	Preview_SkeletalMeshComponent->PrimaryComponentTick.bAllowTickOnDedicatedServer = false;

	Preview_StaticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("Preview_StaticMeshComponent"));
	Preview_StaticMeshComponent->SetupAttachment(Preview_SkeletalMeshComponent);
	Preview_StaticMeshComponent->PrimaryComponentTick.bCanEverTick = false;
	Preview_StaticMeshComponent->PrimaryComponentTick.bStartWithTickEnabled = false;
	Preview_StaticMeshComponent->PrimaryComponentTick.bAllowTickBatching = false;
	Preview_StaticMeshComponent->PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
#endif
}

void AAVVMActorSpawner::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const auto DeferredConstruction = [](const TWeakObjectPtr<AAVVMActorSpawner>& Caller)
	{
		if (!Caller.IsValid())
		{
			return;
		}

		for (const auto& SpawnedActor : Caller->SpawnedActors)
		{
			if (SpawnedActor.IsValid())
			{
				SpawnedActor->Destroy();
			}
		}

		Caller->SpawnedActors.Reset();
		if (IsValid(Caller->ResourceManagerComponent))
		{
			Caller->ResourceManagerComponent->RequestAsyncLoading(Caller->GetOnConstructionRegistryId(), {});
		}
	};

	if (!HasAuthority())
	{
		return;
	}

	const auto* RegistrySubsystem = UDataRegistrySubsystem::Get();
	if (!IsValid(RegistrySubsystem) || !RegistrySubsystem->AreRegistriesInitialized())
	{
		GetWorldTimerManager().SetTimer(TimerHandle_DeferredOnConstructScript,
		                                FTimerDelegate::CreateWeakLambda(this, DeferredConstruction, TWeakObjectPtr(this)),
		                                2.f,
		                                false);
	}
	else
	{
		DeferredConstruction(TWeakObjectPtr(this));
	}
}

void AAVVMActorSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		OnConstruction(GetTransform());
	}

#if WITH_EDITORONLY_DATA
	if (IsValid(Preview_SkeletalMeshComponent))
	{
		Preview_SkeletalMeshComponent->SetSkeletalMesh(nullptr);
	}

	if (IsValid(Preview_StaticMeshComponent))
	{
		Preview_StaticMeshComponent->SetStaticMesh(nullptr);
	}
#endif
}

void AAVVMActorSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);
	StreamableHandle.Reset();
	SpawnedActors.Reset();
}

bool AAVVMActorSpawner::TryLoadActorPreviewInEditor_Implementation(const TArray<FSoftObjectPath>& StaticMeshSoftObjectPaths,
                                                                   const TArray<FSoftObjectPath>& SkeletalMeshSoftObjectPaths)
{
	const auto OnMeshPreviewLoaded = [](const TWeakObjectPtr<AAVVMActorSpawner>& Caller)
	{
		if (!Caller.IsValid() || !Caller->StreamableHandle.IsValid())
		{
			return;
		}

		TArray<UObject*> OutResources{};
		Caller->StreamableHandle->GetLoadedAssets(OutResources);

		for (const UObject* Resource : OutResources)
		{
			ensureAlwaysMsgf(Caller->SetPreviewActor(Resource, Caller->RelativeTransform_SpawnedActor),
			                 TEXT("Failed to Setup actor OnConstructScript"));
		}
	};

	TArray<FSoftObjectPath> Meshes{};
	Meshes.Reserve(StaticMeshSoftObjectPaths.Num() + SkeletalMeshSoftObjectPaths.Num());
	Meshes.Append(SkeletalMeshSoftObjectPaths);
	Meshes.Append(StaticMeshSoftObjectPaths);

	StreamableHandle = UAssetManager::Get().LoadAssetList(Meshes, FStreamableDelegate::CreateWeakLambda(this, OnMeshPreviewLoaded, TWeakObjectPtr(this)));
	return StreamableHandle.IsValid();
}

bool AAVVMActorSpawner::TryLoadActorClassInEditor_Implementation(const TArray<FSoftObjectPath>& SoftObjectPaths)
{
	const auto OnActorClassLoaded = [](const TWeakObjectPtr<AAVVMActorSpawner>& Caller)
	{
		if (!Caller.IsValid() || !Caller->StreamableHandle.IsValid())
		{
			return;
		}

		TArray<UObject*> OutResources{};
		Caller->StreamableHandle->GetLoadedAssets(OutResources);

		for (const UObject* Resource : OutResources)
		{
			const auto* ActorClass = Cast<UClass>(Resource);
			if (!IsValid(ActorClass))
			{
				continue;
			}

			ensureAlwaysMsgf(Caller->SetGameActor(ActorClass, Caller->RelativeTransform_SpawnedActor),
			                 TEXT("Failed to Setup actor OnConstructScript"));
		}
	};

	StreamableHandle = UAssetManager::Get().LoadAssetList(SoftObjectPaths, FStreamableDelegate::CreateWeakLambda(this, OnActorClassLoaded, TWeakObjectPtr(this)));
	return StreamableHandle.IsValid();
}

UAVVMResourceManagerComponent* AAVVMActorSpawner::GetResourceManagerComponent_Implementation() const
{
	return ResourceManagerComponent;
}

const FDataRegistryId& AAVVMActorSpawner::GetOnConstructionRegistryId() const
{
	static FDataRegistryId Empty{};

	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return Empty;
	}

	// @gdemers order matters here!
	if (World->IsGameWorld() || World->IsPlayInEditor())
	{
		return RegistryId_PickupActor;
	}
#if WITH_EDITORONLY_DATA
	else if (World->IsEditorWorld())
	{
		return RegistryId_PreviewItemActor;
	}
#endif
	else
	{
		return Empty;
	}
}

#if WITH_EDITORONLY_DATA
void AAVVMActorSpawner::RefreshPreview()
{
	OnConstruction(GetTransform());
}

bool AAVVMActorSpawner::SetPreviewActor(const UObject* MeshObject, const FTransform& RelativeTransform)
{
	if (!IsValid(Preview_SkeletalMeshComponent) || !IsValid(Preview_StaticMeshComponent))
	{
		return false;
	}

	const auto* SkeletalMesh = Cast<USkeletalMesh>(MeshObject);
	if (IsValid(SkeletalMesh))
	{
		Preview_SkeletalMeshComponent->SetSkeletalMesh(const_cast<USkeletalMesh*>(SkeletalMesh));
		Preview_SkeletalMeshComponent->SetRelativeTransform(RelativeTransform);
		return true;
	}

	const auto* StaticMesh = Cast<UStaticMesh>(MeshObject);
	if (IsValid(StaticMesh))
	{
		Preview_StaticMeshComponent->SetStaticMesh(const_cast<UStaticMesh*>(StaticMesh));
		Preview_StaticMeshComponent->SetRelativeTransform(RelativeTransform);
		return true;
	}

	return false;
}
#endif

bool AAVVMActorSpawner::SetGameActor(const UClass* ActorClass, const FTransform& RelativeTransform)
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return false;
	}

	auto* SpawnedActor = World->SpawnActor<AActor>(const_cast<UClass*>(ActorClass), GetActorLocation() + RelativeTransform.GetLocation(), GetActorRotation() + RelativeTransform.Rotator());
	if (!IsValid(SpawnedActor) ||
		!ensureAlwaysMsgf(SpawnedActor->Implements<UAVVMResourceProvider>(), TEXT("Failed to implement the required interface.")) ||
		!ensureAlwaysMsgf(SpawnedActor->Implements<UAVVMDoesActorSupportRegistryIdPermutation>(), TEXT("Failed to implement the required interface.")))
	{
		return false;
	}

	SpawnedActor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	SpawnedActors.Add(SpawnedActor);

	// @gdemers load the actual item using the pickup actor resource component, and instanced
	// the registry id permutation for the required object.
	auto* NewResourceManagerComponent = IAVVMResourceProvider::Execute_GetResourceManagerComponent(SpawnedActor);
	if (IsValid(NewResourceManagerComponent))
	{
		const FDataRegistryId NewRegistryId = IAVVMDoesActorSupportRegistryIdPermutation::Execute_GetRegistryIdPermutation(SpawnedActor, RegistryId_PreviewItemActor);
		NewResourceManagerComponent->RequestAsyncLoading(NewRegistryId, {});
	}

	return true;
}
