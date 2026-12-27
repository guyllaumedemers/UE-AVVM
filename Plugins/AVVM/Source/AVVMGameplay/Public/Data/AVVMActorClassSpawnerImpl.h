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

#include "UObject/Object.h"

#include "AVVMActorClassSpawnerImpl.generated.h"

struct FDataRegistryId;

/**
 *	Class description:
 *
 *	UAVVMActorClassSpawnerImpl is an abstraction around the implementation details that load Actor Class defined in external modules. This impl allow overrides
 *	in dedicated plugins, enforce separation between modules, and expose creation of actor class to actor spawner under the AVVM plugin using RegistryId.
 */
UCLASS(Abstract, BlueprintType, NotBlueprintable)
class AVVMGAMEPLAY_API UAVVMActorClassSpawnerImpl : public UObject
{
	GENERATED_BODY()

public:
	virtual bool ProcessResources(AActor* NewOuter,
	                              const TArray<UObject*>& Resources) const PURE_VIRTUAL(ProcessResources, return false;);
};
