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

#include "GameStateTeamComponent.h"

#include "AVVMGameMode.h"
#include "AVVMGameSession.h"
#include "AVVMLogger.h"
#include "AVVMNotificationSubsystem.h"
#include "AVVMPlayerState.h"
#include "AVVMWorldSetting.h"
#include "DoesTeamProviderSupportExecution.h"
#include "NonReplicatedPlayerStateTeamComponent.h"
#include "TeamObject.h"
#include "TeamRule.h"
#include "TeamSampleModule.h"
#include "TeamSettings.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "Tags/AVVMGameplayTags.h"
#include "Tags/TeamTags.h"

UGameStateTeamComponent::UGameStateTeamComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bAllowTickBatching = false;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
	SetIsReplicatedByDefault(true);
	
	bReplicateUsingRegisteredSubObjectList = true;
}

void UGameStateTeamComponent::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;

	DOREPLIFETIME_WITH_PARAMS_FAST(UGameStateTeamComponent, Teams, Params);
}

void UGameStateTeamComponent::BeginPlay()
{
	Super::BeginPlay();

	auto* Outer = GetTypedOuter<AGameState>();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTeamSample,
	                Outer,
	                Outer,
	                TEXT("Adding %s."),
	                *GetNameSafe(UGameStateTeamComponent::StaticClass()));

	OwningOuter = Outer;

	// @gdemers we need to bind to this event on both server-client due to racing conditions
	// between Server-Client GameState::PlayerArray getting init after UTeamObject request player UniqueNetId.
	FAVVMOnChannelNotifiedSingleCastDelegate Callback;
	Callback.BindDynamic(this, &UGameStateTeamComponent::OnPlayerStateAddedOrRemoved);

	FAVVMObserverContextArgs ContextArgs;
	ContextArgs.ChannelTag = TAG_AVVMGAMEPLAY_GAMESTATE_ONPLAYERSTATE_ADDED_OR_REMOVED;
	ContextArgs.Callback = Callback;
	UAVVMNotificationSubsystem::Static_RegisterObserver(this, ContextArgs);

#if WITH_SERVER_CODE
	if (!Outer->HasAuthority())
	{
		return;
	}

	GetTeamRuleOnAuthority();

	auto* GameMode = Cast<AAVVMGameMode>(Outer->AuthorityGameMode);
	if (IsValid(GameMode))
	{
		GameMode->GetOnPlayerReadyForUnregistration().AddUObject(this, &UGameStateTeamComponent::OnPlayerStateLogout);
		GameMode->GetOnPlayerReadyForRegistration().AddUObject(this, &UGameStateTeamComponent::OnPlayerStatePostLogin);
	}

	for (const APlayerState* NewPlayerState : Outer->PlayerArray)
	{
		OnPlayerStateAdded(NewPlayerState);
	}
#endif
}

void UGameStateTeamComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	StreamableHandle.Reset();

	auto* Outer = Cast<AGameState>(OwningOuter.Get());
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTeamSample,
	                Outer,
	                Outer,
	                TEXT("Removing %s."),
	                *GetNameSafe(UGameStateTeamComponent::StaticClass()));

#if WITH_SERVER_CODE
	if (!Outer->HasAuthority())
	{
		return;
	}

	for (auto Iterator = Teams.CreateIterator(); Iterator; ++Iterator)
	{
		RemoveReplicatedSubObject(Iterator->Get());
		Iterator.RemoveCurrentSwap();
	}

	FAVVMObserverContextArgs ContextArgs;
	ContextArgs.ChannelTag = TAG_AVVMGAMEPLAY_GAMESTATE_ONPLAYERSTATE_ADDED_OR_REMOVED;
	UAVVMNotificationSubsystem::Static_UnregisterObserver(this, ContextArgs);

	auto* GameMode = Cast<AAVVMGameMode>(Outer->AuthorityGameMode);
	if (IsValid(GameMode))
	{
		GameMode->GetOnPlayerReadyForUnregistration().RemoveAll(this);
		GameMode->GetOnPlayerReadyForRegistration().RemoveAll(this);
	}
#endif
}

void UGameStateTeamComponent::Static_TrySwitchTeam(const UObject* WorldContextObject,
                                                   const APlayerState* NewPlayerState,
                                                   const FGameplayTag& NewTeamTag)
{
	auto* GameStateTeamComponent = UGameStateTeamComponent::GetActorComponent(UGameplayStatics::GetGameState(WorldContextObject));
	if (IsValid(GameStateTeamComponent))
	{
		GameStateTeamComponent->TrySwitchTeam(NewPlayerState, NewTeamTag);
	}
}

void UGameStateTeamComponent::Static_TryForfaiting(const UObject* WorldContextObject,
                                                   const APlayerState* NewPlayerState)
{
	auto* GameStateTeamComponent = UGameStateTeamComponent::GetActorComponent(UGameplayStatics::GetGameState(WorldContextObject));
	if (IsValid(GameStateTeamComponent))
	{
		GameStateTeamComponent->TryForfaiting(NewPlayerState);
	}
}

const TArray<UTeamObject*>& UGameStateTeamComponent::GetTeamObjects() const
{
	return Teams;
}

UGameStateTeamComponent* UGameStateTeamComponent::GetActorComponent(const AActor* NewActor)
{
	return IsValid(NewActor) ? NewActor->GetComponentByClass<UGameStateTeamComponent>() : nullptr;
}

void UGameStateTeamComponent::OnPlayerStateAddedOrRemoved(const TInstancedStruct<FAVVMNotificationPayload>& NewPayload)
{
	const auto* Payload = NewPayload.GetPtr<FAVVMPlayerStatePayload>();
	if (!ensureAlwaysMsgf(Payload != nullptr,
	                      TEXT("Payload couldnt be casted to FAVVMPlayerStatePayload type")))
	{
		return;
	}

	auto* NewPlayerState = const_cast<AAVVMPlayerState*>(Cast<AAVVMPlayerState>(Payload->PlayerState.Get()));
	if (!ensureAlwaysMsgf(IsValid(NewPlayerState),
	                      TEXT("Failed to access PlayerState.")))
	{
		return;
	}

	const auto UniqueNetIdRef = NewPlayerState->GetUniqueId();
	if (!UniqueNetIdRef.IsValid() && !NewPlayerState->GetOnSetPlayerUniqueNetIdDelegate().IsBoundToObject(this))
	{
		NewPlayerState->GetOnSetPlayerUniqueNetIdDelegate().AddUObject(this, &UGameStateTeamComponent::OnPlayerUniqueNetIdReady);
		return;
	}

	if (GetOwnerRole() == ROLE_Authority)
	{
		const bool bWasAddedOrRemoved = Payload->bWasAddedOrRemoved;
		if (bWasAddedOrRemoved)
		{
			OnPlayerStateAdded(NewPlayerState);
		}
		else
		{
			OnPlayerStateRemoved(NewPlayerState);
		}
	}
	else
	{
		// @gdemers address the out-of-order execution issue for UTeamObject Player assignment,
		// and GameState::PlayerArray on client.
		const UTeamObject* Team = UTeamUtils::UTeamUtils::FindPendingPlayerTeam(Teams, NewPlayerState);
		if (IsValid(Team))
		{
			UNonReplicatedPlayerStateTeamComponent::Static_SetTeam(NewPlayerState, Team);
		}
	}
}

void UGameStateTeamComponent::OnPlayerStateAdded(const APlayerState* NewPlayerState)
{
	AVVM_LOGGER_LOG(LogTeamSample,
	                OwningOuter.Get(),
	                OwningOuter.Get(),
	                TEXT("Added %s."),
	                *GetNameSafe(NewPlayerState));
	
	// Problem : APlayerState is added by the game when a player attempt reaching the game, but
	// we may have already requested from the backend the parties composing the game.
	// As such, our pending state may have been modified during the time we wait for the request to respond,
	// and act on a modified collection which isnt accounted for in the party Context struct.

	const bool bIsLocked = SynchronizationLock.IsLocked();
	if (!bIsLocked)
	{
		PendingPlayerStates.Add(TWeakObjectPtr(NewPlayerState));
		// @gdemers theres two cases here to cover :
		// A) We have just entered a new game. we need to configure players team.
		// B) A player joined during an on-going game, and we need to configure their team.
		RequestTeams();
	}
	else
	{
		ScopedLockedPlayerStates.Add(TWeakObjectPtr(NewPlayerState));
	}
}

void UGameStateTeamComponent::OnPlayerStateRemoved(const APlayerState* NewPlayerState)
{
	AVVM_LOGGER_LOG(LogTeamSample,
	                OwningOuter.Get(),
	                OwningOuter.Get(),
	                TEXT("Removed %s."),
	                *GetNameSafe(NewPlayerState));
	
	// @gdemers theres only one case here to cover :
	// A) removal of a player who's already in game.
	UTeamObject* Team = UTeamUtils::UTeamUtils::FindTeam(Teams, NewPlayerState);
	if (IsValid(Team))
	{
		Team->UnRegisterPlayerState(NewPlayerState);
	}
}

void UGameStateTeamComponent::OnPlayerUniqueNetIdReady(const FUniqueNetIdRepl& UniqueNetIdRepl)
{
	const APlayerState* PlayerState = UGameplayStatics::GetPlayerStateFromUniqueNetId(this, UniqueNetIdRepl);
	OnPlayerStateAddedOrRemoved(FAVVMNotificationPayload::Make<FAVVMPlayerStatePayload>(PlayerState, true));
}

void UGameStateTeamComponent::OnPlayerStatePostLogin(const FUniqueNetId& NewPlayerId,
                                                     const APlayerState* NewPlayerState)
{
	// @gdemers our UniqueNetId may have been initialized when first attempting team registration of this player,
	// this ensure we don't process the same player twice.
	UTeamObject* SearchResult = UTeamUtils::FindTeam(Teams, NewPlayerState);
	if (false == IsValid(SearchResult))
	{
		OnPlayerStateAdded(NewPlayerState);
	}
}

void UGameStateTeamComponent::OnPlayerStateLogout(const FUniqueNetId& NewPlayerId,
                                                  const APlayerState* NewPlayerState)
{
	PendingPlayerStates.Remove(NewPlayerState);
	OnPlayerStateRemoved(NewPlayerState);
}

void UGameStateTeamComponent::GetTeamRuleOnAuthority()
{
	const auto OnAsyncLoadComplete = [](const TWeakObjectPtr<UGameStateTeamComponent>& NewGameStateTeamComponent,
	                                    const TWeakObjectPtr<AAVVMWorldSetting>& NewWorldSettings)
	{
		if (!NewGameStateTeamComponent.IsValid() || !NewWorldSettings.IsValid())
		{
			return;
		}

		TSharedPtr<FStreamableHandle> Handle = NewGameStateTeamComponent->StreamableHandle;
		if (!Handle.IsValid())
		{
			return;
		}

		const auto* RuleClass = Cast<UClass>(Handle->GetLoadedAsset());
		if (!IsValid(RuleClass))
		{
			return;
		}

		NewGameStateTeamComponent->TeamRule = NewWorldSettings->GetOrCreatePluginRule<UTeamRule>(TAG_WORLD_RULE_TEAM, RuleClass);
		NewGameStateTeamComponent->RequestTeams();
	};

	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	auto* WorldSettings = Cast<AAVVMWorldSetting>(World->GetWorldSettings());
	if (IsValid(WorldSettings))
	{
		// @gdemers IMPORTANT : Automated Test fail to cache streamable handle during async process for some unknown reason.
		const auto Callback = FStreamableDelegate::CreateWeakLambda(this, OnAsyncLoadComplete, TWeakObjectPtr(this), TWeakObjectPtr(WorldSettings));
		WorldSettings->SyncLoadPluginRule(UTeamSettings::GetTeamRuleClass(), Callback, StreamableHandle);
	}
}

void UGameStateTeamComponent::RequestTeams()
{
	if (!TeamRule.IsValid())
	{
		return;
	}

	if (SynchronizationLock.IsLocked() || (PendingPlayerStates.IsEmpty() && ScopedLockedPlayerStates.IsEmpty()))
	{
		return;
	}

	if (!ScopedLockedPlayerStates.IsEmpty())
	{
		PendingPlayerStates.Append(ScopedLockedPlayerStates);
		ScopedLockedPlayerStates.Reset();
	}

	// @gdemers can be locked from our async loading Rule process and subsequent events from an incoming player
	// connections joining the game.
	SynchronizationLock.Lock();

	// @gdemers we need to prevent retrieving connection Id of Player whos UniqueNetId has already been
	// unregistered from the AVVMGameSession. This may be due to an early leave/disconnect, or map transition.
	const TArray<APlayerState*> PendingPlayers = ClearDanglingPlayerStates();
	if (PendingPlayers.IsEmpty())
	{
		SynchronizationLock.UnLock();
	}
	else
	{
		// @gdemers we expect your project to have some form of backend from which we can retrieve information
		// based on GameSession information.
		FOnBackendTeamRequestCompleteDelegate Callback;
		Callback.BindDynamic(this, &UGameStateTeamComponent::OnTeamReceived);
		GetBackendTeams(PendingPlayers, Callback);
	}
}

TArray<APlayerState*> UGameStateTeamComponent::ClearDanglingPlayerStates()
{
	TArray<APlayerState*> OutResults{};
	for (auto Iterator = PendingPlayerStates.CreateIterator(); Iterator; ++Iterator)
	{
		if (!Iterator->IsValid() || (Iterator->IsValid() && !AAVVMGameSession::Static_IsPlayerPresent(this, Iterator->Get())))
		{
			PendingPlayerStates.RemoveSingleSwap(*Iterator);
		}
		else
		{
			// @gdemers BP_RequestGameSessionParties call require non const ptr to compile
			OutResults.Add(const_cast<APlayerState*>(Iterator->Get()));
		}
	}

	return OutResults;
}

void UGameStateTeamComponent::GetBackendTeams(const TArray<APlayerState*>& PendingPlayers,
                                              const FOnBackendTeamRequestCompleteDelegate& Callback)
{
	const auto* GameState = Cast<AGameState>(OwningOuter.Get());
	if (!IsValid(GameState))
	{
		return;
	}

	const AGameModeBase* GameMode = GameState->AuthorityGameMode;
	if (!IsValid(GameMode))
	{
		return;
	}

	const AGameSession* GameSession = GameMode->GameSession;
	if (IsValid(GameSession))
	{
		BP_RequestGameSessionParties(GameSession->SessionName, PendingPlayers, Callback);
	}
}

void UGameStateTeamComponent::BP_ExecuteDelegateCallback(const FOnBackendTeamRequestCompleteDelegate& Callback,
                                                         const bool bWasSuccess,
                                                         const TArray<FAVVMParty>& NewParties)
{
	Callback.ExecuteIfBound(bWasSuccess, NewParties);
}

void UGameStateTeamComponent::OnTeamReceived(const bool bWasSuccess,
                                             const TArray<FAVVMParty>& NewParties)
{
	if (NewParties.IsEmpty())
	{
		SynchronizationLock.UnLock();
		return;
	}

	const auto OutOfScopeCallback = [](const TWeakObjectPtr<UGameStateTeamComponent>& Caller)
	{
		if (Caller.IsValid())
		{
			Caller->RequestTeams();
		}
	};

	auto Callback = FSimpleDelegate::CreateWeakLambda(this, OutOfScopeCallback, TWeakObjectPtr<UGameStateTeamComponent>(this));
	FAVVMScopedLock ScopedLock = SynchronizationLock.Make(MoveTemp(Callback));

	if (!ensureAlways(bWasSuccess))
	{
		return;
	}

	// @gdemers we need to clear again any dangling reference to prevent possible false access to
	// invalid player connection.
	const TArray<APlayerState*> PendingPlayers = ClearDanglingPlayerStates();
	if (PendingPlayers.IsEmpty())
	{
		return;
	}

	MARK_PROPERTY_DIRTY_FROM_NAME(UGameStateTeamComponent, Teams, this);
	for (auto Iterator = Teams.CreateIterator(); Iterator; ++Iterator)
	{
		RemoveReplicatedSubObject(Iterator->Get());
	}

	TArray<UTeamObject*> OutTeam = MoveTemp(Teams);
	TArray<TWeakObjectPtr<const APlayerState>> OldUnassignedPlayers = MoveTemp(PendingPlayerStates);
	UTeamUtils::CreateOrAppendTeams(OwningOuter.Get(), NewParties, TeamRule.Get(), OldUnassignedPlayers, OutTeam);
	PendingPlayerStates.Append(OldUnassignedPlayers);

	Teams.Reset(OutTeam.Num());
	for (UTeamObject* NewTeam : OutTeam)
	{
		AddReplicatedSubObject(NewTeam);
		Teams.Add(NewTeam);
	}
}

void UGameStateTeamComponent::OnRep_OnTeamChanged(const TArray<UTeamObject*>& OldTeams)
{
	for (const UTeamObject* OldTeam : OldTeams)
	{
		if (!IsValid(OldTeam))
		{
			continue;
		}

		FAVVMNotificationContextArgs ContextArgs;
		ContextArgs.ChannelTag = TAG_TEAM_DESTROYED_NOTIFICATION;
		ContextArgs.Payload = OldTeam->GetTeamPayload();
		ContextArgs.Target = OwningOuter.Get();
		UAVVMNotificationSubsystem::Static_BroadcastChannel(this, ContextArgs);
	}

	for (const UTeamObject* NewTeam : Teams)
	{
		if (!IsValid(NewTeam))
		{
			continue;
		}

		FAVVMNotificationContextArgs ContextArgs;
		ContextArgs.ChannelTag = TAG_TEAM_CREATED_NOTIFICATION;
		ContextArgs.Payload = NewTeam->GetTeamPayload();
		ContextArgs.Target = OwningOuter.Get();
		UAVVMNotificationSubsystem::Static_BroadcastChannel(this, ContextArgs);
	}
}

void UGameStateTeamComponent::TrySwitchTeam_Implementation(const APlayerState* NewPlayerState,
                                                           const FGameplayTag& NewTeamTag)
{
	const auto* Team = UNonReplicatedPlayerStateTeamComponent::Static_GetTeamObject(NewPlayerState);
	if (!ensureAlwaysMsgf(IsValid(Team), TEXT("Invalid Team!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTeamSample,
	                this,
	                NewPlayerState,
	                TEXT("Player attempt changing team tag from %s, to %s."),
	                *Team->GetTeamTag().ToString(),
	                *NewTeamTag.ToString());

	FSwitchTeamContext Context;
	Context.OldTeamTag = Team->GetTeamTag();
	Context.NewTeamTag = NewTeamTag;
	Context.PlayerState = NewPlayerState;

	IDoesTeamProviderSupportExecution::Execute_SwitchTeam(OwningOuter.Get(), Context);
}

void UGameStateTeamComponent::TryForfaiting_Implementation(const APlayerState* NewPlayerState)
{
	const auto* Team = UNonReplicatedPlayerStateTeamComponent::Static_GetTeamObject(NewPlayerState);
	if (!ensureAlwaysMsgf(IsValid(Team), TEXT("Invalid Team!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTeamSample,
	                this,
	                NewPlayerState,
	                TEXT("Player attempt forfeit on team %s."),
	                *GetNameSafe(Team));

	IDoesTeamProviderSupportExecution::Execute_Forfait(OwningOuter.Get(), NewPlayerState);
}
