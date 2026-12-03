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

#include "AVVMOnlineInterface.h"
#include "ModularGameMode.h"

#include "AVVMGameMode.generated.h"

class AGameStateBase;
class AAVVMWorldSetting;
class UAVVMGameModeAdditive;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnPlayerReadyForUnregistrationDelegate, const FUniqueNetId& NewPlayerId, const APlayerState* NewPlayerState);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnPlayerReadyForRegistrationDelegate, const FUniqueNetId& NewPlayerId, const APlayerState* NewPlayerState);

/**
 *	@gdemers a CVar for forcing match ending.
 */
static TAutoConsoleVariable<bool> CVarGameModeForceMatchEnding(TEXT("AVVM.GameMode.ForceMatchEnding"),
                                                               false,
                                                               TEXT("Force the GameMode ending by bypassing normal game loop."),
                                                               ECVF_Cheat);

/**
 *	Class description:
 *
 *	FAVVMGameModeRuleTagAggregator is a context struct that aggregate Rule tags relevant to AGameMode execution.
 */
USTRUCT(BlueprintType)
struct AVVMGAMEPLAY_API FAVVMGameModeRuleTagAggregator
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTag MatchStartTag{FGameplayTag::EmptyTag};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTag MatchEndTag{FGameplayTag::EmptyTag};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTag MatchPostEndTag{FGameplayTag::EmptyTag};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTag MatchProgressTag{FGameplayTag::EmptyTag};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTag PlayerAcceptanceTag{FGameplayTag::EmptyTag};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTag SpawnPointSelectionTag{FGameplayTag::EmptyTag};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FGameplayTag DefaultPawnSpawnConditionsTag{FGameplayTag::EmptyTag};
};

/**
 *	Class description:
 *
 *	AAVVMGameMode is a GFP Receiver who registers with the GameFeatureFramework and react to GFP actions. It expects to receive system specific components depending on your project needs.
 *	
 *	IMPORTANT : Replicated systems SHOULD BE managed through a component added via GFP. Unreal's USubsystem derived classes CANNOT be replicated! Doing this approach makes for a more modular system
 *	due to component addition and removal no longer requiring hard references in the Actor derived class.
 *
 *	Note : for your UI systems. We expect to push an AVVMComponent with a pre-defined list of UAVVMPresenter class on it! Additionally, by implementing the api defined in the interface below,
 *	you will be able to forward gameplay information without creating dependencies between modules. However, it comes with a price due to interface dispatch!
 */
UCLASS()
class AVVMGAMEPLAY_API AAVVMGameMode : public AModularGameMode,
                                       public IAVVMOnlineBattlePassInterface,
                                       public IAVVMOnlineChallengesInterface,
                                       public IAVVMOnlineFriendInterface,
                                       public IAVVMOnlineIdentityInterface,
                                       public IAVVMOnlineMessagingInterface,
                                       public IAVVMOnlinePartyInterface,
                                       public IAVVMOnlineStoreInterface
{
	GENERATED_BODY()

	FOnPlayerReadyForUnregistrationDelegate OnPlayerReadyForUnregistration;
	FOnPlayerReadyForRegistrationDelegate OnPlayerReadyForRegistration;

public:
	AAVVMGameMode(const FObjectInitializer& ObjectInitializer);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	bool GetCVarValue_ForceMatchEnding() const;

	FOnPlayerReadyForUnregistrationDelegate& GetOnPlayerReadyForUnregistration();
	FOnPlayerReadyForRegistrationDelegate& GetOnPlayerReadyForRegistration();

protected:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsMatchInProgress() const override;
	virtual bool ReadyToStartMatch_Implementation() override;
	virtual bool ReadyToEndMatch_Implementation() override;
	virtual bool HasMatchEnded() const override;

	virtual void StartMatch() override;
	virtual void EndMatch() override;

	UFUNCTION(CallInEditor)
	void OnGameStateSet(AGameStateBase* NewGameState);

	// @gdemers handle player joining/leaving AGameSession.
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	void RegisterPlayerWithAuthoritativeSubsystem(const APlayerState* NewPlayer) const;
	void UnregisterPlayerFromAuthoritativeSubsystem(const APlayerState* NewPlayer) const;

	// @gdemers handle pawn creation failure, and spawn location. (pawn configuration should be handled within component base systems)
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual void FailedToRestartPlayer(AController* NewPlayer) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bAllowServerProcessExit{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bDoesAcceptAnyPlayerLogin{true};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldUseCustomPlayerStartPositionFilters{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bShouldDeferDefaultPawnCreation{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	FAVVMGameModeRuleTagAggregator RuleTagAggregator{};

	UPROPERTY(Transient, BlueprintReadOnly)
	TWeakObjectPtr<const AAVVMWorldSetting> WorldSetting = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly)
	TMap<FName, TObjectPtr<UAVVMGameModeAdditive>> RuntimeGameModeAdditives{};

	// @gdemers IMPORTANT : If a GFP is added late in the AGameMode loop,
	// we may still want to add UAVVMGameModeAdditive behaviour based on unused parameters.
	UPROPERTY(Transient, BlueprintReadOnly)
	TArray<FString> FailedProjectOrPluginGameModeAdditiveOptions{};

	// @gdemers internal context object for tracking player attempts
	// to finding a valid start position.
	struct FAVVMPlayerRetryTracker
	{
		TMap<TWeakObjectPtr<AController>/*Player*/, TPair<int32/*Counter*/, FTimerHandle>> CounterPerPlayer;
	} PlayerRetryTracker;

private:
	void Terminate();
	virtual void TerminateDedicatedServer();
	virtual void TerminateListenServer();
	virtual void RecycleProcess();

	friend class UAVVMGameModeAdditiveUtils;
};
