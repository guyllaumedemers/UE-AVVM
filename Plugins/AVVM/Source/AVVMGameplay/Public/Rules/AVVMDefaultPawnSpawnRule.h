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

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "AVVMDefaultPawnSpawnRule.generated.h"

class UAnimInstance;
class UCameraModifier;
class UNiagaraSystem;

/**
 *	Class description:
 *
 *	UAVVMDefaultPawnSpawnRule is a UObject instance that define the conditions required for the AGameMode
*	default Pawn creation.
 *	
 *	Example : Our loadout system is done async, and require resolving complex attachment of meshes. This is done
 *	over multiple frames. As such, player should be hidden, or disable until fully ready.
 *	
 *	This can be used in both gameplay, and lobby!
 */
UCLASS()
class AVVMGAMEPLAY_API UAVVMDefaultPawnSpawnRule : public UAVVMWorldRule
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UFUNCTION(BlueprintNativeEvent)
	bool Predicate_HasMetDefaultPawnSpawnRequirements(const AGameModeBase* GameMode, const APlayerController* PC) const;
	virtual bool Predicate_HasMetDefaultPawnSpawnRequirements_Implementation(const AGameModeBase* GameMode, const APlayerController* PC) const PURE_VIRTUAL(Predicate_HasMetDefaultPawnSpawnRequirements_Implementation, return false;);

	UFUNCTION(BlueprintNativeEvent)
	void ConfigurePlayerReadyForPlay(APawn* Pawn) const;
	void ConfigurePlayerReadyForPlay_Implementation(APawn* Pawn) const PURE_VIRTUAL(ConfigurePlayerReadyForPlay_Implementation, return;);

	UFUNCTION(BlueprintNativeEvent)
	void ConfigurePlayerPendingForPlay(APawn* Pawn) const;
	void ConfigurePlayerPendingForPlay_Implementation(APawn* Pawn) const PURE_VIRTUAL(ConfigurePlayerPendingForPlay_Implementation, return;);
	
protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTagContainer WaitUntilTagsRemoval{FGameplayTagContainer::EmptyContainer};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ToolTip="True in most case, certain lobbies require static players and run simple animation."))
	bool bShouldEnableMovement{true};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldOverridePlayerAnimation{false};

	// @gdemers to play an ability during the spawn process on top of your output pose, as you would during character selection,
	// we suggest using AnimNotify embedded in the anim sequences.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(EditCondition="bShouldOverridePlayerAnimation"))
	TSoftClassPtr<UAnimInstance> OverrideAnimationClass = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldAttachVfxOnSpawn{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ToolTip="To spawn vfx at anchor on a Skeleton Socket or other source type.", EditCondition="bShouldAttachVfxOnSpawn"))
	TMap<FName/*Socket FName*/, TSoftClassPtr<UNiagaraSystem>> VfxClassesOnSpawn{};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldPlayAudioCueOnSpawn{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(EditCondition="bShouldPlayAudioCueOnSpawn"))
	TMap<FGameplayTag/*Src type*/, FGameplayTag/*Audio cue tag*/> AudioOnSpawn{};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldApplyCameraModifier{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(EditCondition="bShouldApplyCameraModifier"))
	TSoftClassPtr<UCameraModifier> SpawnCameraModifierClass = nullptr;
};
