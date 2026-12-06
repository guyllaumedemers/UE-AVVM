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
#include "Components/ActorComponent.h"

#if !UE_BUILD_SHIPPING
#include "Misc/AutomationTest.h"
#endif

#include "NonReplicatedPlayerStateTeamComponent.generated.h"

class APawn;
class APlayerState;
class UTeamObject;

/**
 *	Class description:
 *
 *	UNonReplicatedPlayerStateTeamComponent is a server-client component that identify APlayerState parenting to a remote Team. User
 *	requests for team actions should be piped through this component.
 *	
 *	Note : Due to SubObjectReplication list being handled on the UGameStateTeamComponent, Replication of the Owning team isnt required,
 *	and instead is simulated on both server-client.
 */
UCLASS(ClassGroup=("Team"), Blueprintable, meta=(BlueprintSpawnableComponent))
class TEAMSAMPLE_API UNonReplicatedPlayerStateTeamComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNonReplicatedPlayerStateTeamComponent(const FObjectInitializer& ObjectInitializer);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable)
	static void Static_SetTeam(const APlayerState* NewPlayerState,
	                           const UTeamObject* NewTeam);

	UFUNCTION(BlueprintCallable)
	static const UTeamObject* Static_GetTeamObject(const APlayerState* NewPlayerState);

protected:
	static UNonReplicatedPlayerStateTeamComponent* GetActorComponent(const AActor* NewActor);
	void SetTeam(const UTeamObject* NewTeam);
	const UTeamObject* GetTeamObject() const;

	UFUNCTION()
	void OnPawnSet(APlayerState* Player,
	               APawn* NewPawn,
	               APawn* OldPawn);

	UFUNCTION(BlueprintImplementableEvent)
	void BP_SetTeamVisual(const FGameplayTag& TeamTag);

	UPROPERTY(Transient, BlueprintReadOnly)
	TWeakObjectPtr<const UTeamObject> OwningTeam = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly)
	TWeakObjectPtr<const APlayerState> OwningOuter = nullptr;

#if WITH_AUTOMATION_TESTS
	friend class ATeamNetTestReplicatedPlayerState;
#endif
};
