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

#include "AVVMGameMode.h"
#include "AVVMGameState.h"
#include "AVVMPlayerState.h"

#include "AutomatedTestTeamActor.generated.h"

class UGameStateTeamComponent;
class UNonReplicatedPlayerStateTeamComponent;

/**
 *	Class description:
 *
 *	ATeamNetTestGameMode is an Actor class to run behaviour during Automated Testing.
 */
UCLASS()
class TEAMSAMPLEAUTOMATEDTEST_API ATeamNetTestGameMode : public AAVVMGameMode
{
	GENERATED_BODY()

public:
	ATeamNetTestGameMode(const FObjectInitializer& ObjectInitializer);
};

/**
 *	Class description:
 *
 *	ATeamNetTestGameState is an Actor class to run behaviour during Automated Testing.
 */
UCLASS()
class TEAMSAMPLEAUTOMATEDTEST_API ATeamNetTestGameState : public AAVVMGameState
{
	GENERATED_BODY()

public:
	ATeamNetTestGameState(const FObjectInitializer& ObjectInitializer);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UGameStateTeamComponent> TeamComponent = nullptr;
};

/**
 *	Class description:
 *
 *	ATeamNetTestReplicatedPlayerState is an Actor class to run behaviour during Automated Testing.
 */
UCLASS()
class TEAMSAMPLEAUTOMATEDTEST_API ATeamNetTestReplicatedPlayerState : public AAVVMPlayerState
{
	GENERATED_BODY()

public:
	ATeamNetTestReplicatedPlayerState(const FObjectInitializer& ObjectInitializer);
	bool HasTeam() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UNonReplicatedPlayerStateTeamComponent> TeamComponent = nullptr;
};
