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
#include "AVVMGameStatePostEndingComponent.h"

#include "AVVMGameMode.h"
#include "AVVMGameSession.h"
#include "AVVMGameState.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Payloads/AVVMComplexPayloads.h"
#include "Rules/AVVMPostMatchEndingRule.h"
#include "Tags/AVVMGameplayTags.h"

void UAVVMGameStatePostEndingComponent::BeginPlay()
{
	Super::BeginPlay();

	auto* Outer = GetTypedOuter<AAVVMGameState>();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogGameplay,
	                Outer,
	                Outer,
	                TEXT("Adding %s."),
	                *GetNameSafe(UAVVMGameStatePostEndingComponent::StaticClass()));

	OwningOuter = Outer;

	// @gdemers only broadcast on server
	Outer->GetOnGameStatePostEnding().AddUObject(this, &UAVVMGameStatePostEndingComponent::OnGameStatePostEnding);
	Outer->GetOnPlayerArrayResized().AddUObject(this, &UAVVMGameStatePostEndingComponent::OnPlayerArrayResized);
}

void UAVVMGameStatePostEndingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// @gdemers const_cast here so we prevent any edit to the cached outer at runtime.
	auto* Outer = const_cast<AAVVMGameState*>(OwningOuter.Get());
	if (IsValid(Outer))
	{
		Outer->GetOnGameStatePostEnding().RemoveAll(this);
		Outer->GetOnPlayerArrayResized().RemoveAll(this);
	}

	AVVM_LOGGER_LOG(LogGameplay,
	                OwningOuter.Get(),
	                OwningOuter.Get(),
	                TEXT("Removing %s."),
	                *GetNameSafe(UAVVMGameStatePostEndingComponent::StaticClass()));
}

bool UAVVMGameStatePostEndingComponent::AreAllExitConditionsMet() const
{
	return bPostEndingCompleted;
}

void UAVVMGameStatePostEndingComponent::OnGameStatePostEnding(const FAVVMPostEndingContext& PostEndingContext)
{
	if (PostEndingContext.bShouldPreventMovementPostMatchEnd)
	{
		DisablePlayerMovements();
	}

	SessionTimeoutHandle = StartAuthoritativeTimeout(PostEndingContext.SessionExpirationTimeout);
	if (!ensureAlwaysMsgf(OwningOuter.IsValid(), TEXT("Failed to access Owning Outer.")))
	{
		return;
	}

	// @gdemers raise whatever fence we care about so to prevent player interaction in post-match end.
	if (!PostEndingContext.bDoesWaitForExitRequest)
	{
		PostEndTimeoutHandle = StartAuthoritativeTimeout(PostEndingContext.PostMatchEndTimeout);
	}

	// @gdemers timestamp player representation before anyone left, and resolve early leavers if exist
	const FString PartyProxies = AAVVMGameSession::Static_GetPlayersOnMatchEnd(this, OwningOuter->PlayerArray);
	// @gdemers raise post-match screen
	Multicast_StartPostEndingFlow(PartyProxies);
}

void UAVVMGameStatePostEndingComponent::OnPlayerArrayResized(AAVVMPlayerState* NewPlayerState,
                                                             const bool bExpanded)
{
	if (bExpanded || !OwningOuter.IsValid())
	{
		return;
	}
	else
	{
		// @gdemers if all players left, we should just close the running session
		// without ending sequence, or have already run the ending sequence.
		bPostEndingCompleted = OwningOuter->PlayerArray.IsEmpty();
	}
}

FTimerHandle UAVVMGameStatePostEndingComponent::StartAuthoritativeTimeout(const float Timeout)
{
	FTimerHandle OutTimerHandle{};

	const UWorld* World = GetWorld();
	if (!ensureAlwaysMsgf(IsValid(World), TEXT("Failed to access valid World.")))
	{
		return OutTimerHandle;
	}

	const auto OnPostEndingFlowCompleted = [](const TWeakObjectPtr<UAVVMGameStatePostEndingComponent>& Caller)
	{
		if (ensureAlwaysMsgf(Caller.IsValid(), TEXT("Failed to resolve ending flow.")))
		{
			Caller->bPostEndingCompleted = true;
		}
	};

	World->GetTimerManager().SetTimer(OutTimerHandle,
									  FTimerDelegate::CreateWeakLambda(this, OnPostEndingFlowCompleted, TWeakObjectPtr(this)),
									  Timeout,
									  false);

	return OutTimerHandle;
}

void UAVVMGameStatePostEndingComponent::DisablePlayerMovements() const
{
	if (!ensureAlwaysMsgf(OwningOuter.IsValid(), TEXT("Invalid Outer!")))
	{
		return;
	}

	for (const auto& PlayerState : OwningOuter->PlayerArray)
	{
		const auto* Pawn = IsValid(PlayerState) ? PlayerState->GetPawn() : nullptr;
		if (!IsValid(Pawn))
		{
			continue;
		}

		auto* CMC = Cast<UCharacterMovementComponent>(Pawn->GetMovementComponent());
		if (IsValid(CMC))
		{
			CMC->DisableMovement();
		}
	}
}

void UAVVMGameStatePostEndingComponent::Multicast_StartPostEndingFlow(FString PartyProxies) const
{
	FAVVMNotificationContextArgs ContextArgs;
	ContextArgs.ChannelTag = TAG_AVVMGAMEPLAY_GAMESTATE_MATCH_POST_ENDING_READY;
	ContextArgs.Payload = FAVVMNotificationPayload::Make<FAVVMStringPayload>(MoveTemp(PartyProxies));
	ContextArgs.Target = OwningOuter.Get();
	UAVVMNotificationSubsystem::Static_BroadcastChannel(this, ContextArgs);
}
