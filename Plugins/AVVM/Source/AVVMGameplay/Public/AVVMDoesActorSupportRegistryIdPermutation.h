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
#include "UObject/Interface.h"

#include "AVVMDoesActorSupportRegistryIdPermutation.generated.h"

/**
 *	Class description:
 *
 *	UAVVMDoesActorSupportRegistryIdPermutation is an interface class that allow external actors to mutate passed-in RegistryId, and return
 *	a RegistryType combination thats only known to their plugin/module.
 *	
 *	IMPORTANT : This can ONLY work if the RowName in the ActorDefinition Data Table follow the required convention.
 *	See InventorySample for more details about UItemObject data definition!
 */
UINTERFACE(BlueprintType, Blueprintable)
class AVVMGAMEPLAY_API UAVVMDoesActorSupportRegistryIdPermutation : public UInterface
{
	GENERATED_BODY()
};

class AVVMGAMEPLAY_API IAVVMDoesActorSupportRegistryIdPermutation
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent)
	FDataRegistryId GetRegistryIdPermutation(const FDataRegistryId& RegistryId) const;
	virtual FDataRegistryId GetRegistryIdPermutation_Implementation(const FDataRegistryId& RegistryId) const PURE_VIRTUAL(PermuteRegistryId_Implementation, return FDataRegistryId{};);
};
