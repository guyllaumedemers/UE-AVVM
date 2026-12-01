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

#include "Components/ActorComponent.h"
#include "StructUtils/InstancedStruct.h"

#include "AVVMGameStatePostEndingComponent.generated.h"

class AAVVMGameState;
struct FAVVMPostEndingContext;

/**
 *	Class description:
 *
 *	UAVVMGameStatePostEndingComponent is a component system that capture GameMode Match Ending event and streamline the
 *	execution sequence for actions such as showing progression earnings, before leaving the level.
 */
UCLASS(ClassGroup=("AVVMGameplay"), Blueprintable, meta=(BlueprintSpawnableComponent))
class AVVMGAMEPLAY_API UAVVMGameStatePostEndingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable)
	bool AreAllExitConditionsMet() const;

protected:
	UFUNCTION(CallInEditor)
	void OnGameStatePostEnding(const FAVVMPostEndingContext& PostEndingContext);

	UFUNCTION(CallInEditor)
	void OnPlayerStateAddedOrRemoved(const TInstancedStruct<FAVVMNotificationPayload>& NewPayload);

	FTimerHandle StartAuthoritativeTimeout(const float Timeout);
	void DisablePlayerMovements() const;

	UFUNCTION()
	void Multicast_StartPostEndingFlow(FString PartyProxies) const;

	UPROPERTY(Transient, BlueprintReadOnly)
	TWeakObjectPtr<const AAVVMGameState> OwningOuter = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly)
	bool bPostEndingCompleted{false};

	FTimerHandle SessionTimeoutHandle{};
	FTimerHandle PostEndTimeoutHandle{};
};
