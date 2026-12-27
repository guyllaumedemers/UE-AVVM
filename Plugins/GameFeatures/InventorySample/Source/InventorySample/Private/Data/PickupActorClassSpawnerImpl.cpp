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
#include "Data/PickupActorClassSpawnerImpl.h"

#include "AVVMDoesActorSupportSpawningEditorActor.h"
#include "AVVMToolkitUtils.h"
#include "PickupActor.h"
#include "Data/AVVMActorDefinitionDataAsset.h"
#include "Engine/World.h"

bool UPickupActorClassSpawnerImpl::ProcessResources(AActor* NewOuter,
                                                    const TArray<UObject*>& Resources) const
{
	if (!ensureAlwaysMsgf(IsValid(NewOuter), TEXT("Owning Outer invalid.")) ||
		!ensureAlwaysMsgf(NewOuter->Implements<UAVVMDoesActorSupportSpawningEditorActor>(), TEXT("Doesnt implement required interface.")) ||
		!UAVVMToolkitUtils::HasNetworkAuthority(NewOuter))
	{
		return false;
	}

	TArray<FSoftObjectPath> OutOverrideActorClass{};
	TArray<FSoftObjectPath> OutSkeletalMeshOverrides{};
	TArray<FSoftObjectPath> OutStaticMeshOverrides{};
	for (const UObject* Resource : Resources)
	{
		const auto* ActorDefinitionDataAsset = Cast<UAVVMActorDefinitionDataAsset>(Resource);
		if (!IsValid(ActorDefinitionDataAsset))
		{
			continue;
		}

		OutOverrideActorClass.Add(ActorDefinitionDataAsset->GetActorClassSoftObjectPath());
		OutSkeletalMeshOverrides.Add(ActorDefinitionDataAsset->GetOverrideSkeletalMeshSoftObjectPath());
		OutStaticMeshOverrides.Add(ActorDefinitionDataAsset->GetOverrideStaticMeshSoftObjectPath());
	}

	const UWorld* World = NewOuter->GetWorld();
	if (!IsValid(World))
	{
		return false;
	}

	// @gdemers order matters here!
	if (World->IsGameWorld() || World->IsPlayInEditor())
	{
		return IAVVMDoesActorSupportSpawningEditorActor::Execute_TryLoadActorClassInEditor(NewOuter, OutOverrideActorClass);
	}
#if WITH_EDITORONLY_DATA
	else if (World->IsEditorWorld())
	{
		return IAVVMDoesActorSupportSpawningEditorActor::Execute_TryLoadActorPreviewInEditor(NewOuter, OutStaticMeshOverrides, OutSkeletalMeshOverrides);
	}
#endif
	else
	{
		return false;
	}
}
