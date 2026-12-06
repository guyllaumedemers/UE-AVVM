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
#include "TeamObject.h"

#include "AVVMGameSession.h"
#include "AVVMLogger.h"
#include "AVVMOnlineModule.h"
#include "AVVMOnlineUtils.h"
#include "AVVMOnlinePlayerStringParser.h"
#include "OnlineSubsystemTypes.h"
#include "NonReplicatedPlayerStateTeamComponent.h"
#include "TeamRule.h"
#include "TeamSampleModule.h"
#include "Backend/AVVMOnlinePlayer.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "Tags/TeamTags.h"

FTeamPayload::FTeamPayload(const TArray<FString>& NewPlayerUniqueNetIds,
                           const FGameplayTag& NewTeamTag)
	: TeamTag(NewTeamTag),
	  PlayerUniqueNetIds(NewPlayerUniqueNetIds)
{
}

void UTeamObject::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	UObject::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;

	DOREPLIFETIME_WITH_PARAMS_FAST(UTeamObject, PlayerUniqueNetIds, Params);
	DOREPLIFETIME_WITH_PARAMS_FAST(UTeamObject, TeamTag, Params);
	DOREPLIFETIME_WITH_PARAMS_FAST(UTeamObject, PartyUniqueId, Params);
}

bool UTeamObject::IsSupportedForNetworking() const
{
	return true;
}

#if UE_WITH_IRIS
void UTeamObject::RegisterReplicationFragments(UE::Net::FFragmentRegistrationContext& Context, UE::Net::EFragmentRegistrationFlags RegistrationFlags)
{
	// Build descriptors and allocate PropertyReplicaitonFragments for this object
	UE::Net::FReplicationFragmentUtil::CreateAndRegisterFragmentsForObject(this, Context, RegistrationFlags);
}
#endif // UE_WITH_IRIS

TInstancedStruct<FAVVMNotificationPayload> UTeamObject::GetTeamPayload() const
{
	return FAVVMNotificationPayload::Make<FTeamPayload>(PlayerUniqueNetIds, TeamTag);
}

const FGameplayTag& UTeamObject::GetTeamTag() const
{
	return TeamTag;
}

void UTeamObject::RegisterPlayerState(const APlayerState* NewPlayerState, const FString& NewPlayerUniqueNetId)
{
	MARK_PROPERTY_DIRTY_FROM_NAME(UTeamObject, PlayerUniqueNetIds, this);
	PlayerUniqueNetIds.AddUnique(NewPlayerUniqueNetId);

	const auto* Outer = GetTypedOuter<AActor>();
	if (IsValid(Outer) && IsValid(NewPlayerState))
	{
		AVVM_LOGGER_LOG(LogTeamSample,
		                Outer,
		                Outer,
		                TEXT("Registering %s with Team %s."),
		                *GetNameSafe(NewPlayerState),
		                *GetName());
	}

	UNonReplicatedPlayerStateTeamComponent::Static_SetTeam(NewPlayerState, this);
}

void UTeamObject::UnRegisterPlayerState(const APlayerState* OldPlayerState)
{
	const FString PlayerUniqueNetId = UAVVMOnlineUtils::GetUniqueNetId(OldPlayerState);

	MARK_PROPERTY_DIRTY_FROM_NAME(UTeamObject, PlayerUniqueNetIds, this);
	PlayerUniqueNetIds.Remove(PlayerUniqueNetId);

	const auto* Outer = GetTypedOuter<AActor>();
	if (IsValid(Outer) && IsValid(OldPlayerState))
	{
		AVVM_LOGGER_LOG(LogTeamSample,
		                Outer,
		                Outer,
		                TEXT("Unregistering %s with Team %s."),
		                *GetNameSafe(OldPlayerState),
		                *GetName());
	}

	UNonReplicatedPlayerStateTeamComponent::Static_SetTeam(OldPlayerState, nullptr);
}

void UTeamObject::OnRep_OnTeamCompositionChanged(const TArray<FString>& OldPlayerUniqueNetIds)
{
	const TSet<FString> QuickAccess{OldPlayerUniqueNetIds};
	for (const auto& PlayerUniqueNetId : PlayerUniqueNetIds)
	{
		const APlayerState* NewPlayer = UGameplayStatics::GetPlayerStateFromUniqueNetId(this, (FUniqueNetIdRef)FUniqueNetIdString::Create(PlayerUniqueNetId, TEXT("")));
		if (!IsValid(NewPlayer))
		{
			AVVM_LOGGER_LOG(LogTeamSample,
			                this,
			                this,
			                TEXT("Failed to retrieved APlayerState during Team Object Replication %s."),
			                *PlayerUniqueNetId);

			PendingPlayerUniqueNetIds.Add(PlayerUniqueNetId);
		}
		else
		{
			UNonReplicatedPlayerStateTeamComponent::Static_SetTeam(NewPlayer, QuickAccess.Contains(PlayerUniqueNetId) ? this : nullptr);
		}
	}

	FAVVMNotificationContextArgs ContextArgs;
	ContextArgs.ChannelTag = TAG_TEAM_COMPOSITION_CHANGED_NOTIFICATION;
	ContextArgs.Payload = GetTeamPayload();
	ContextArgs.Target = nullptr;
	UAVVMNotificationSubsystem::Static_BroadcastChannel(this, ContextArgs);
}

void UTeamObject::ClearPendingPlayer(const FString& PlayerUniqueNetId)
{
	if (PendingPlayerUniqueNetIds.Contains(PlayerUniqueNetId))
	{
		PendingPlayerUniqueNetIds.Remove(PlayerUniqueNetId);
	}
}

void UTeamUtils::CreateOrAppendTeams(UObject* Outer,
                                     const TArray<FAVVMParty>& NewParties,
                                     const UTeamRule* Rule,
                                     TArray<TWeakObjectPtr<const APlayerState>>& OutUnassignedPlayerStates,
                                     TArray<UTeamObject*>& OutTeams)
{
	if (!IsValid(Rule))
	{
		return;
	}

	TArray<FGameplayTag> DuplicatedTags = Rule->GetTags();
	bool bHasInitialized = true;
	
	if (OutTeams.IsEmpty())
	{
		OutTeams.Reset(NewParties.Num());
		bHasInitialized = false;
	}

	for (const FAVVMParty& Party : NewParties)
	{
		if (!bHasInitialized)
		{
			UTeamObject* NewTeam = UTeamUtils::CreateTeam(Outer, Party, OutUnassignedPlayerStates);
			if (!IsValid(NewTeam))
			{
				continue;
			}

			if (ensureAlwaysMsgf(!DuplicatedTags.IsEmpty(),
			                     TEXT("TeamTags were not configured. Attempting assignment on Empty set.")))
			{
				MARK_PROPERTY_DIRTY_FROM_NAME(UTeamObject, PartyUniqueId, NewTeam);
				MARK_PROPERTY_DIRTY_FROM_NAME(UTeamObject, TeamTag, NewTeam);
				NewTeam->TeamTag = DuplicatedTags.Pop();
				NewTeam->PartyUniqueId = Party.UniqueId;
				
				OutTeams.Add(NewTeam);
			}
		}
		else
		{
			UTeamObject* OldTeam = UTeamUtils::FindTeam(OutTeams, Party.UniqueId);
			UTeamUtils::AppendTeam(Party.PlayerConnectionIds, OldTeam, OutUnassignedPlayerStates);
		}
	}
}

UTeamObject* UTeamUtils::CreateTeam(UObject* Outer,
                                    const FAVVMParty& NewParty,
                                    TArray<TWeakObjectPtr<const APlayerState>>& OutUnassignedPlayerStates)
{
	UTeamObject* NewTeam = NewObject<UTeamObject>(Outer);
	AVVM_LOGGER_LOG(LogTeamSample,
	                Outer,
	                Outer,
	                TEXT("Creating new team %s."),
	                *GetNameSafe(NewTeam));

	AppendTeam(NewParty.PlayerConnectionIds, NewTeam, OutUnassignedPlayerStates);
	return NewTeam;
}

void UTeamUtils::AppendTeam(const TArray<int32>& NewPlayerConnectionIds,
                            UTeamObject* NewTeam,
                            TArray<TWeakObjectPtr<const APlayerState>>& OutUnassignedPlayerStates)
{
	if (!IsValid(NewTeam))
	{
		return;
	}

	UAVVMOnlinePlayerStringParser* OnlineStringParser = FAVVMOnlineModule::GetJsonParser_Player();
	if (!ensureAlwaysMsgf(IsValid(OnlineStringParser),
	                      TEXT("FAVVMOnlineModule::GetJsonParser doesn't reference a valid parser.")))
	{
		return;
	}

	for (const int32 PlayerConnectionId : NewPlayerConnectionIds)
	{
		const FString UniqueNetId = AAVVMGameSession::Static_GetPlayerUniqueId(NewTeam, PlayerConnectionId);
		const TWeakObjectPtr<const APlayerState>* SearchResult = OutUnassignedPlayerStates.FindByPredicate([SearchNetId = FStringView(UniqueNetId)](const TWeakObjectPtr<const APlayerState>& Player)
		{
			const FString UniqueNetId = UAVVMOnlineUtils::GetUniqueNetId(Player.Get());
			return !UniqueNetId.IsEmpty() && UniqueNetId.Equals(SearchNetId.GetData());
		});

		if (SearchResult != nullptr)
		{
			NewTeam->RegisterPlayerState(SearchResult->Get(), UniqueNetId);
			ensureAlwaysMsgf(OutUnassignedPlayerStates.RemoveSingleSwap(*SearchResult) > 0, TEXT("Failed to remove"));
		}
	}
}

UTeamObject* UTeamUtils::FindTeam(const TArray<UTeamObject*>& NewTeams,
                                  const int32 NewPartyUniqueId)
{
	UTeamObject* const* SearchResult = NewTeams.FindByPredicate([SearchPartyId = NewPartyUniqueId](const UTeamObject* NewTeam)
	{
		return IsValid(NewTeam) && (NewTeam->PartyUniqueId == SearchPartyId);
	});

	return (SearchResult != nullptr) ? *SearchResult : nullptr;
}

UTeamObject* UTeamUtils::FindTeam(const TArray<UTeamObject*>& NewTeams,
                                  const APlayerState* NewPlayerState)
{
	UTeamObject* const* SearchResult = NewTeams.FindByPredicate([SearchNetId = UAVVMOnlineUtils::GetUniqueNetId(NewPlayerState)](const UTeamObject* NewTeam)
	{
		return IsValid(NewTeam) && (NewTeam->PlayerUniqueNetIds.Contains(SearchNetId));
	});

	return (SearchResult != nullptr) ? *SearchResult : nullptr;
}

const UTeamObject* UTeamUtils::FindPendingPlayerTeam(const TArray<UTeamObject*>& NewTeams,
                                                     const APlayerState* NewPlayerState)
{
	const UTeamObject* const* SearchResult = NewTeams.FindByPredicate([SearchNetId = UAVVMOnlineUtils::GetUniqueNetId(NewPlayerState)](const UTeamObject* NewTeam)
	{
		return IsValid(NewTeam) && (NewTeam->PendingPlayerUniqueNetIds.Contains(SearchNetId));
	});

	return (SearchResult != nullptr) ? *SearchResult : nullptr;
}

void UTeamUtils::ClearPendingPlayerTeam(const APlayerState* NewPlayerState,
                                        const UTeamObject* Team)
{
	const FString PlayerUniqueId = UAVVMOnlineUtils::GetUniqueNetId(NewPlayerState);
	auto* NewTeam = const_cast<UTeamObject*>(Team);
	if (IsValid(NewTeam) && NewTeam->PendingPlayerUniqueNetIds.Contains(PlayerUniqueId))
	{
		NewTeam->PendingPlayerUniqueNetIds.Remove(PlayerUniqueId);
	}
}
