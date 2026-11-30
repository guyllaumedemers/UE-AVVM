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

#include "AVVMWorldSetting.h"

#include "AVVMPostMatchEndingRule.generated.h"

class AAVVMGameState;

/**
 *	Class description:
 *	
 *	FAVVMPostEndingContext is a context struct encapsulating UAVVMPostMatchEndingRule properties
 *	so it can be passed around easily.
 */
USTRUCT(BlueprintType)
struct AVVMGAMEPLAY_API FAVVMPostEndingContext
{
	GENERATED_BODY()

	UPROPERTY(Transient, BlueprintReadWrite)
	bool bDoesWaitForExitRequest{false};

	UPROPERTY(Transient, BlueprintReadWrite)
	float PostMatchEndTimeout{60.f};

	UPROPERTY(Transient, BlueprintReadWrite)
	bool bShouldPreventMovementPostMatchEnd{false};

	UPROPERTY(Transient, BlueprintReadWrite)
	float SessionExpirationTimeout{120.f};
};

/**
 *	Class description:
 *	
 *	UAVVMPostMatchEndingRule is a World Rule that define conditions managing GameMode closure event deferral.
 */
UCLASS()
class AVVMGAMEPLAY_API UAVVMPostMatchEndingRule : public UAVVMWorldRule
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent)
	bool Predicate_HasPostMatchEndingCompleted(const AAVVMGameState* GameState) const;
	virtual bool Predicate_HasPostMatchEndingCompleted_Implementation(const AAVVMGameState* GameState) const;

	UFUNCTION(BlueprintCallable)
	FAVVMPostEndingContext GetPostEndingContext() const;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ToolTip="Do we wait on all player setting themselves as ready to exit?"))
	bool bDoesWaitForExitRequest{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(EditCondition="!bDoesWaitForExitRequest"))
	float PostMatchEndTimeout{60.f};
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldPreventMovementPostMatchEnd{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ToolTip="If players remains on ending screen too long."))
	float SessionExpirationTimeout{120.f};
};
