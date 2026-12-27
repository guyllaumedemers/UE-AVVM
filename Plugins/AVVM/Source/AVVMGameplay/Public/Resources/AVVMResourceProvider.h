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

#include "DataRegistryId.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UObject/Interface.h"

#include "AVVMResourceProvider.generated.h"

class UAVVMResourceManagerComponent;
class UAVVMResourceHandlingImpl;

/**
 *	Class description:
 *
 *	UAVVMResourceProvider provide a resource definition via Registry id and support recursive request for loading nested resources.
 */
UINTERFACE(BlueprintType, Blueprintable)
class AVVMGAMEPLAY_API UAVVMResourceProvider : public UInterface
{
	GENERATED_BODY()
};

class AVVMGAMEPLAY_API IAVVMResourceProvider
{
	GENERATED_BODY()

public:
	// @gdemers allow retrieval of RegistryId relevant to Provider type.
	UFUNCTION(CallInEditor, BlueprintCallable, BlueprintNativeEvent)
	TArray<FDataRegistryId> GetResourceDefinitionRegistryIds() const;
	virtual TArray<FDataRegistryId> GetResourceDefinitionRegistryIds_Implementation() const PURE_VIRTUAL(GetResourceDefinitionRegistryIds_Implementation, return TArray<FDataRegistryId>(););
	
	// @gdemers allow retrieval of RegistryId from backend {FActorContent.UniqueId} relevant to Provider type.
	UFUNCTION(CallInEditor, BlueprintCallable, BlueprintNativeEvent)
	int32 GetProviderUniqueId() const;
	virtual int32 GetProviderUniqueId_Implementation() const PURE_VIRTUAL(GetProviderUniqueId_Implementation, return INDEX_NONE;);

	UFUNCTION(CallInEditor, BlueprintCallable, BlueprintNativeEvent)
	TArray<FDataRegistryId> CheckIsDoneAcquiringResources(const TArray<UObject*>& Resources) const;
	virtual TArray<FDataRegistryId> CheckIsDoneAcquiringResources_Implementation(const TArray<UObject*>& Resources) const PURE_VIRTUAL(CheckIsDoneAcquiringResources_Implementation, return TArray<FDataRegistryId>{};);

	UFUNCTION(CallInEditor, BlueprintCallable, BlueprintNativeEvent)
	UAVVMResourceManagerComponent* GetResourceManagerComponent() const;
	virtual UAVVMResourceManagerComponent* GetResourceManagerComponent_Implementation() const PURE_VIRTUAL(GetResourceManagerComponent_Implementation, return nullptr;);
};

/**
 *	Class description:
 *
 *	UAVVMResourceHandlingBlueprintFunctionLibrary define a set of api to allow reusability and circumvent some issues that arise
 *	with design decision and how BP prevent Dynamic Delegates from being broadcast from BP code.
 */
UCLASS(BlueprintType)
class AVVMGAMEPLAY_API UAVVMResourceHandlingBlueprintFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="AVVM|Utils")
	static TArray<FDataRegistryId> CheckResources(TSubclassOf<UAVVMResourceHandlingImpl> ResourceHandlingImplClass,
	                                              UActorComponent* ActorComponent,
	                                              const TArray<UObject*>& Resources);

	UFUNCTION(BlueprintCallable, Category="AVVM|Utils")
	static bool CheckActorClass(TSubclassOf<UAVVMActorClassSpawnerImpl> ActorClassSpawnerImplClass,
	                            AActor* NewOuter,
	                            const TArray<UObject*>& Resources);
};
