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

#include "GameplayTagContainer.h"
#include "Rules/AVVMSpawnPointRule.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "TeamSpawnRule.generated.h"

class UTeamSpawnSubsystem;
class UTeamStartComponent;

/**
 *	Class description:
 *
 *	FWorldContextArgs is a context struct that encapsulate world data to run validation on spawn point.
 */
USTRUCT(BlueprintType)
struct TEAMSAMPLE_API FWorldContextArgs
{
	GENERATED_BODY()

	UPROPERTY(Transient, BlueprintReadWrite)
	FGameplayTag WinningTeam{FGameplayTag::EmptyTag};

	// @gdemers could be multiple in a split screen coop.
	UPROPERTY(Transient, BlueprintReadWrite)
	TArray<FGameplayTag> LosingTeams{};

	// @gdemers AI or PC posses
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<const AController>> Players{};
};

/**
 *	Class description:
 *
 *	UTeamSpawnCondition is a UObject type that verify the world state, compare against internal conditions, and output
 *	results for APlayerStart selection.
 */
UCLASS(BlueprintType, Blueprintable)
class TEAMSAMPLE_API UTeamSpawnCondition : public UObject
{
	GENERATED_BODY()

public:
	virtual bool Predicate(const FWorldContextArgs& NewContextArgs,
	                       const UTeamStartComponent* SpawnPoint,
	                       const APlayerState* OldPlayerState/*Player To Respawn*/) const PURE_VIRTUAL(Predicate, return false;);
};

/**
 *	Class description:
 *
 *	UTeamSpawnWeightRule is a UObject type that handle priority between two UTeamStartComponent
 *	who's Predicate resolved as TRUE.
 */
UCLASS(BlueprintType, Blueprintable)
class TEAMSAMPLE_API UTeamSpawnWeightRule : public UObject
{
	GENERATED_BODY()

public:
	virtual const UTeamStartComponent* Weight(const UTeamStartComponent* ChoiceA,
	                                          const UTeamStartComponent* ChoiceB) const PURE_VIRTUAL(Weight, return nullptr;);
};

/**
 *	Class description:
 *
 *	UTeamSpawnRule is a Rule referenced in AVVMWorldSettings. This system defines behavior specific
 *	to level spawn locations.
 *
 *	This can be used to define conditions for spawning a player in a lobby or during gameplay, and
 *	weight location selection based on project specific systems.
 */
UCLASS()
class TEAMSAMPLE_API UTeamSpawnRule : public UAVVMSpawnPointRetrySearchRule
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	const TArray<TSoftClassPtr<UTeamSpawnCondition>>& GetSpawnConditionClasses() const;
	const TSoftClassPtr<UTeamSpawnWeightRule>& GetSpawnWeightRuleClass() const;

	// @gdemers override to handle call to UTeamSpawnSubsystem::TryGetPlayerStart from
	// with AVVMGameMode::FindPlayerStart.
	virtual bool Predicate_GetSpawnPoint_Implementation(const TArray<AActor*>& SpawnPoints,
	                                                    const AController* Player,
	                                                    AActor*& OutActor) const override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldCheckConditionsBeforeSpawn{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(EditCondition="bShouldCheckConditionsBeforeSpawn"))
	TArray<TSoftClassPtr<UTeamSpawnCondition>> SpawnConditionClasses{};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bDoesSupportSpawnWeight{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(EditCondition="bDoesSupportSpawnWeight"))
	TSoftClassPtr<UTeamSpawnWeightRule> SpawnWeightRuleClass = nullptr;
};
