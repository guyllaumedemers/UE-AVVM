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

#include "AVVMScopedUtils.h"
#include "Components/ActorComponent.h"
#include "StructUtils/InstancedStruct.h"

#include "GameStateTeamComponent.generated.h"

class APlayerState;
struct FAVVMNotificationPayload;
struct FAVVMParty;
class FUniqueNetId;
struct FStreamableHandle;
class UTeamObject;
class UTeamRule;

DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnBackendTeamRequestCompleteDelegate,
                                   const bool, bWasSuccess,
                                   const TArray<FAVVMParty>&, NewParties);

/**
 *	Class description:
 *
 *	UGameStateTeamComponent is a server-client component that store the team information retrieved from backend, and expose features defined by user provided Ruleset
 *	referenced in AWorldSetting.
 */
UCLASS(ClassGroup=("Team"), Blueprintable, meta=(BlueprintSpawnableComponent))
class TEAMSAMPLE_API UGameStateTeamComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGameStateTeamComponent(const FObjectInitializer& ObjectInitializer);
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable)
	static void Static_TrySwitchTeam(const UObject* WorldContextObject,
	                                 const APlayerState* NewPlayerState,
	                                 const FGameplayTag& NewTeamTag);

	UFUNCTION(BlueprintCallable)
	static void Static_TryForfaiting(const UObject* WorldContextObject,
	                                 const APlayerState* NewPlayerState);

	UFUNCTION(BlueprintCallable)
	const TArray<UTeamObject*>& GetTeamObjects() const;

protected:
	static UGameStateTeamComponent* GetActorComponent(const AActor* NewActor);

	UFUNCTION(CallInEditor)
	void OnPlayerStateAddedOrRemoved(const TInstancedStruct<FAVVMNotificationPayload>& NewPayload);

	UFUNCTION()
	void OnPlayerStateAdded(const APlayerState* NewPlayerState);

	UFUNCTION()
	void OnPlayerStateRemoved(const APlayerState* NewPlayerState);

	UFUNCTION(CallInEditor)
	void OnPlayerUniqueNetIdReady(const FUniqueNetIdRepl& UniqueNetIdRepl);

	void OnPlayerStatePostLogin(const FUniqueNetId& NewPlayerId, const APlayerState* NewPlayerState);
	void OnPlayerStateLogout(const FUniqueNetId& NewPlayerId, const APlayerState* NewPlayerState);

	void GetTeamRuleOnAuthority();
	void RequestTeams();
	TArray<APlayerState*> ClearDanglingPlayerStates();
	void GetBackendTeams(const TArray<APlayerState*>& PendingPlayers, const FOnBackendTeamRequestCompleteDelegate& Callback);

	UFUNCTION(BlueprintImplementableEvent)
	void BP_RequestGameSessionParties(const FName SessionName,
	                                  const TArray<APlayerState*>& PendingPlayers,
	                                  const FOnBackendTeamRequestCompleteDelegate& Callback);

	UFUNCTION(BlueprintCallable)
	void BP_ExecuteDelegateCallback(const FOnBackendTeamRequestCompleteDelegate& Callback,
	                                const bool bWasSuccess,
	                                const TArray<FAVVMParty>& NewParties);

	UFUNCTION(CallInEditor)
	void OnTeamReceived(const bool bWasSuccess, const TArray<FAVVMParty>& NewParties);

	UFUNCTION()
	void OnRep_OnTeamChanged(const TArray<UTeamObject*>& OldTeams);

	UFUNCTION(Server, Reliable)
	void TrySwitchTeam(const APlayerState* NewPlayerState, const FGameplayTag& NewTeamTag);

	UFUNCTION(Server, Reliable)
	void TryForfaiting(const APlayerState* NewPlayerState);

	UPROPERTY(Transient, BlueprintReadOnly)
	TWeakObjectPtr<const UTeamRule> TeamRule = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, ReplicatedUsing="OnRep_OnTeamChanged")
	TArray<TObjectPtr<UTeamObject>> Teams{};

	UPROPERTY(Transient, meta=(ToolTip="Players waiting to be assigned to a team based on data from backend."))
	TArray<TWeakObjectPtr<const APlayerState>> PendingPlayerStates{};

	UPROPERTY(Transient, meta=(ToolTip="Players waiting to be assigned to a team based on data from backend. But that came AFTER a backend request was sent."))
	TArray<TWeakObjectPtr<const APlayerState>> ScopedLockedPlayerStates{};

	UPROPERTY(Transient, BlueprintReadOnly)
	TWeakObjectPtr<AActor> OwningOuter = nullptr;

	TSharedPtr<FStreamableHandle> StreamableHandle = nullptr;
	FAVVMGameThreadLock SynchronizationLock{};
};
