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
#include "PlayerStateTeamComponent.h"

#include "AVVMLogger.h"
#include "TeamObject.h"
#include "TeamSampleModule.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Tags/TeamTags.h"

UNonReplicatedPlayerStateTeamComponent::UNonReplicatedPlayerStateTeamComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bAllowTickBatching = false;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
	SetIsReplicatedByDefault(false);

	bReplicateUsingRegisteredSubObjectList = false;
}

void UNonReplicatedPlayerStateTeamComponent::BeginPlay()
{
	Super::BeginPlay();

	auto* Outer = GetTypedOuter<AActor>();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTeamSample,
	                Outer,
	                Outer,
	                TEXT("Adding %s."),
	                *GetNameSafe(UNonReplicatedPlayerStateTeamComponent::StaticClass()));

	OwningOuter = Outer;
}

void UNonReplicatedPlayerStateTeamComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	auto* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTeamSample,
	                Outer,
	                Outer,
	                TEXT("Removing %s."),
	                *GetNameSafe(UNonReplicatedPlayerStateTeamComponent::StaticClass()));
}

const UTeamObject* UNonReplicatedPlayerStateTeamComponent::Static_GetTeamObject(const APlayerState* NewPlayerState)
{
	const auto* PlayerStateTeamComponent = UNonReplicatedPlayerStateTeamComponent::GetActorComponent(NewPlayerState);
	return IsValid(PlayerStateTeamComponent) ? PlayerStateTeamComponent->GetTeamObject() : nullptr;
}

UNonReplicatedPlayerStateTeamComponent* UNonReplicatedPlayerStateTeamComponent::GetActorComponent(const AActor* NewActor)
{
	return IsValid(NewActor) ? NewActor->GetComponentByClass<UNonReplicatedPlayerStateTeamComponent>() : nullptr;
}

void UNonReplicatedPlayerStateTeamComponent::SetTeam(const UTeamObject* NewTeam)
{
	const UTeamObject* OldTeam = OwningTeam.Get();
	OwningTeam = NewTeam;

#if !WITH_SERVER_CODE
	auto* Outer = OwningOuter.Get();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	FStringView OldTeamName{TEXT("")};
	if (IsValid(OldTeam))
	{
		OldTeamName = OldTeam->GetName();
	}

	const UTeamObject* NewTeam = OwningTeam.Get();
	if (!IsValid(NewTeam))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTeamSample,
	                Outer,
	                Outer,
	                TEXT("Player changed Team from %s, to %s."),
	                OldTeamName.GetData(),
	                *GetNameSafe(NewTeam));

	FAVVMNotificationContextArgs ContextArgs;
	ContextArgs.ChannelTag = TAG_TEAM_OWNERSHIP_CHANGED_NOTIFICATION;
	ContextArgs.Payload = NewTeam->GetTeamPayload();
	ContextArgs.Target = Outer;
	UAVVMNotificationSubsystem::Static_BroadcastChannel(this, ContextArgs);
#endif
}

const UTeamObject* UNonReplicatedPlayerStateTeamComponent::GetTeamObject() const
{
	return OwningTeam.Get();
}
