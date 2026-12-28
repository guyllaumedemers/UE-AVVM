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

#include "UObject/Interface.h"

#include "AVVMDoesActorSupportSpawningEditorActor.generated.h"

/**
 *	Class description:
 *
 *	UAVVMDoesActorSupportSpawningEditorActor is an interface class to be implemented by an Actor type that requires Spawning an Editor Preview/& instance of a different Actor Class at Editor/& Runtime Time.
 *	This is mostly used to allow item spawning, or statically placed actor in world using RegistryId referenced on the implementing class.
 */
UINTERFACE(BlueprintType, Blueprintable)
class AVVMGAMEPLAY_API UAVVMDoesActorSupportSpawningEditorActor : public UInterface
{
	GENERATED_BODY()
};

class AVVMGAMEPLAY_API IAVVMDoesActorSupportSpawningEditorActor
{
	GENERATED_BODY()

public:
	UFUNCTION(CallInEditor, BlueprintNativeEvent)
	bool TryLoadActorPreviewInEditor(const TArray<FSoftObjectPath>& StaticMeshSoftObjectPaths, const TArray<FSoftObjectPath>& SkeletalMeshSoftObjectPaths);
	virtual bool TryLoadActorPreviewInEditor_Implementation(const TArray<FSoftObjectPath>& StaticMeshSoftObjectPaths, const TArray<FSoftObjectPath>& SkeletalMeshSoftObjectPaths) PURE_VIRTUAL(TryLoadActorPreviewInEditor_Implementation, return false;);

	UFUNCTION(CallInEditor, BlueprintNativeEvent)
	bool TryLoadActorClassInEditor(const TArray<FSoftObjectPath>& SoftObjectPaths);
	virtual bool TryLoadActorClassInEditor_Implementation(const TArray<FSoftObjectPath>& SoftObjectPaths) PURE_VIRTUAL(TryLoadActorClassInEditor_Implementation, return false;);
};
