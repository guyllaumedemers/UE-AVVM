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
#include "AVVMPlayerController.h"

#include "AVVMGameState.h"
#include "AVVMReplicatedTagComponent.h"
#include "TimerManager.h"
#include "Ability/AVVMAbilityInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CheatManagerDefines.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Inputs/AVVMGameFrameworkInputMappingContextManager.h"
#include "Kismet/GameplayStatics.h"

#if UE_WITH_CHEAT_MANAGER
#include "GameFramework/CheatManager.h"
#endif

AAVVMPlayerController::AAVVMPlayerController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilityInputComponent = ObjectInitializer.CreateDefaultSubobject<UAVVMAbilityInputComponent>(this, TEXT("AbilityInputComponent"));
	ReplicatedTagComponent = ObjectInitializer.CreateDefaultSubobject<UAVVMReplicatedTagComponent>(this, TEXT("ReplicatedTagComponent"));
	
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.bAllowTickBatching = true;
	PrimaryActorTick.bAllowTickOnDedicatedServer = true;
	SetReplicateMovement(true);
	bReplicates = true;
}

void AAVVMPlayerController::BeginPlay()
{
	Super::BeginPlay();
}

void AAVVMPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UAVVMGameFrameworkInputMappingContextManager::RemoveGameFrameworkInputMappingContextReceiver(this);
	
	Super::EndPlay(EndPlayReason);
}

void AAVVMPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();

	if (HasAuthority())
	{
		// @gdemers handle rejection of our player state following the reception of a valid UniqueNetId.
		// IMPORTANT : Safe to call, our PlayerState is fully initialized with a valid UniqueNetId, and we have a valid UNetConnection tied to our PC.
		auto* GameState = Cast<AAVVMGameState>(UGameplayStatics::GetGameState(this));
		if (IsValid(GameState))
		{
			GameState->Server_HandleRejectedLogin(PlayerState);
		}
	}
	else
	{
		UAVVMGameFrameworkInputMappingContextManager::AddGameFrameworkInputMappingContextReceiver(this);
	}
}

void AAVVMPlayerController::AddCheats(bool bForce)
{
#if UE_WITH_CHEAT_MANAGER
	// @gdemers launching dedicated server under separate process in PIE fails to
	// define a cheat manager if we dont enforce it.
	bForce = true;
	if (IsNetMode(NM_Client))
	{
		CheatManager = NewObject<UCheatManager>(this, CheatClass);
		CheatManager->InitCheatManager();
	}
	else
#endif
	{
		Super::AddCheats(bForce);
	}
}

void AAVVMPlayerController::Client_AlignAfterTeleport_Implementation(const FVector& ServerLocation,
                                                                     const FRotator& ServerRotator,
                                                                     const FVector& ServerVelocity,
                                                                     const bool bResetCamera)
{
	APawn* NewPawn = GetPawn();
	if (!IsValid(NewPawn))
	{
		return;
	}

	// @gdemers bypass client RPC since we are RPCing, and teleport the player toward our new location/orientation.
	SetControlRotation(ServerRotator);
	if (bResetCamera && IsValid(PlayerCameraManager))
	{
		PlayerCameraManager->SetGameCameraCutThisFrame();
	}

	auto* CMC = Cast<UCharacterMovementComponent>(NewPawn->GetMovementComponent());
	if (!IsValid(CMC))
	{
		return;
	}

	CMC->StopMovementImmediately();
	CMC->bOrientRotationToMovement = false;
	CMC->bJustTeleported = true;

	NewPawn->TeleportTo(ServerLocation, ServerRotator, false, true);

	CMC->Velocity = ServerVelocity;
	CMC->UpdateComponentVelocity();

	GetWorldTimerManager().SetTimerForNextTick([WeakCMC = TWeakObjectPtr(CMC)]()
	{
		if (WeakCMC.IsValid())
		{
			WeakCMC->bOrientRotationToMovement = true;
		}
	});
}
