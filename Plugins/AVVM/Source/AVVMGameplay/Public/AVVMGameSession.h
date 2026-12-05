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
#include "GameFramework/GameSession.h"

#include "AVVMGameSession.generated.h"

struct FAVVMPlayerPreset;
struct FAVVMPlayerProfile;
class APlayerState;

DECLARE_MULTICAST_DELEGATE(FAVVMOnGameSessionEnding_RequestPlayerUpdateDelegate);

/**
 *	Class description:
 *	
 *	FAVVMBackendSessionPayload is a context struct that aggregate all information about players that participate in
 *	the running GameSession.
 */
USTRUCT(BlueprintType)
struct AVVMGAMEPLAY_API FAVVMBackendSessionPayload
{
	GENERATED_BODY()

	UPROPERTY(Transient, BlueprintReadWrite)
	TMap<FString/*{FUniqueNetId}*/, int32/*{FAVVMPlayerConnection::UniqueId}*/> PlayerConnectionIds{};

	UPROPERTY(Transient, BlueprintReadWrite)
	TMap<int32/*{FAVVMPlayerConnection::UniqueId}*/, int32/*{FAVVMPlayerProfile::UniqueId}*/> ProfileIds{};

	UPROPERTY(Transient, BlueprintReadWrite)
	TMap<int32/*{FAVVMPlayerProfile::UniqueId}*/, int32/*{FAVVMPlayerPreset::UniqueId}*/> PresetIds{};

	UPROPERTY(Transient, BlueprintReadWrite)
	TMap<int32/*{FAVVMPlayerProfile::UniqueId}*/, FString/*FAVVMPlayerProfile*/> ResolvedProfiles{};

	UPROPERTY(Transient, BlueprintReadWrite)
	TMap<int32/*{FAVVMPlayerPreset::UniqueId}*/, FString/*FAVVMPlayerPreset*/> ResolvedPresets{};
};

/**
 *	Class description:
 *	
 *	AAVVMGameSession is a server sided actor who tracking player connection to gameplay session. It may also exist
 *	on your client if the lobby is simulated (example: Offline lobby), and not within a shared level/hub.
 */
UCLASS()
class AVVMGAMEPLAY_API AAVVMGameSession : public AGameSession
{
	GENERATED_BODY()

	FAVVMOnGameSessionEnding_RequestPlayerUpdateDelegate OnGameSessionEnding_RequestPlayerUpdate{};

public:
	virtual void RegisterPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& UniqueId, bool bWasFromInvite) override;
	virtual void UnregisterPlayer(const APlayerController* ExitingPlayer) override;
	// @gdemers IMPORTANT Be aware that AAVVMGameSession::HandleMatchHasEnded is invoked first (before GameState End) during
	// GameMode ending sequence. This makes it a good place to timestamp the player representation before showing to remote clients.
	virtual void HandleMatchHasEnded() override;

	FAVVMOnGameSessionEnding_RequestPlayerUpdateDelegate& GetOnGameSessionEnding_RequestPlayerUpdate();

	UFUNCTION(BlueprintCallable)
	static bool Static_IsPlayerPresent(const UObject* WorldContextObject,
	                                   const APlayerState* PlayerState);

	UFUNCTION(BlueprintCallable)
	static int32 Static_GetPlayerConnectionId(const UObject* WorldContextObject,
	                                          const APlayerState* PlayerState);

	UFUNCTION(BlueprintCallable)
	static void Static_MakePlayerProfileId(const UObject* WorldContextObject,
	                                       const APlayerState* PlayerState,
	                                       const FAVVMPlayerProfile& NewPlayerProfile);

	UFUNCTION(BlueprintCallable)
	static int32 Static_GetPlayerProfileId(const UObject* WorldContextObject,
	                                       const APlayerState* PlayerState);

	UFUNCTION(BlueprintCallable)
	static void Static_MakePlayerPresetId(const UObject* WorldContextObject,
	                                      const APlayerState* PlayerState,
	                                      const FAVVMPlayerPreset& NewPlayerPreset);

	UFUNCTION(BlueprintCallable)
	static int32 Static_GetPlayerPresetId(const UObject* WorldContextObject,
	                                      const APlayerState* PlayerState);

	UFUNCTION(BlueprintCallable)
	static FString Static_GetPlayerUniqueId(const UObject* WorldContextObject,
	                                        const int32 PlayerConnectionId);

	UFUNCTION(BlueprintCallable)
	static TArray<int32> Static_GetPlayerPresetItems(const UObject* WorldContextObject,
	                                                 const int32 ProfileId);

	UFUNCTION(BlueprintCallable)
	static TArray<int32> Static_GetPlayerInventoryDependencyGraph(const UObject* WorldContextObject,
	                                                              const int32 ProfileId);

	UFUNCTION(BlueprintCallable)
	static TArray<int32> Static_GetPlayerInventoryItems(const UObject* WorldContextObject,
	                                                    const int32 ProfileId);

	UFUNCTION(BlueprintCallable)
	static TArray<int32> Static_GetActorInventoryItems(const UObject* WorldContextObject,
	                                                   const int32 ProfileId);

	UFUNCTION(BlueprintCallable)
	static FString Static_ModifyPlayerProfileInventory(const UObject* WorldContextObject,
	                                                   const int32 ProfileId,
	                                                   const TArray<int32>& NewItems);

	UFUNCTION(BlueprintCallable)
	static FGameplayTag Static_GetPlayerPresetSlot(const UObject* WorldContextObject,
	                                               const int32 ProfileId,
	                                               const int32 PrivateItemId);

	UFUNCTION(BlueprintCallable)
	static FGameplayTag Static_GetActorPresetSlot(const UObject* WorldContextObject,
	                                              const int32 ProfileId,
	                                              const int32 PrivateItemId);

	UFUNCTION(BlueprintCallable)
	static TArray<int32> Static_GetPlayerSkillDependencyGraph(const UObject* WorldContextObject,
	                                                          const int32 ProfileId);

	UFUNCTION(BlueprintCallable)
	static TArray<int32> Static_GetPlayerSkillTreeNodes(const UObject* WorldContextObject,
	                                                    const int32 ProfileId);

	UFUNCTION(BlueprintCallable)
	static TArray<int32> Static_GetActorSkillTreeNodes(const UObject* WorldContextObject,
	                                                   const int32 ProfileId,
	                                                   const int32 PrivateItemId);

	UFUNCTION(BlueprintCallable)
	static FString Static_GetPlayersOnMatchEnd(const UObject* WorldContextObject,
	                                           const TArray<APlayerState*>& PlayerStates);

protected:
	static AAVVMGameSession* Get(const UObject* WorldContextObject);
	int32 GetPlayerConnectionId(const APlayerState* PlayerState) const;
	int32 GetPlayerProfileId(const APlayerState* PlayerState) const;
	int32 GetPlayerPresetId(const APlayerState* PlayerState) const;
	FString GetPlayerUniqueId(const int32 PlayerConnectionId) const;
	TArray<int32> GetPlayerPresetItems(const int32 ProfileId) const;
	TArray<int32> GetPlayerInventoryDependencyGraph(const int32 ProfileId) const;
	TArray<int32> GetPlayerInventoryItems(const int32 ProfileId) const;
	TArray<int32> GetActorInventoryItems(const int32 ProfileId) const;
	TArray<int32> GetPlayerSkillDependencyGraph(const int32 ProfileId) const;
	TArray<int32> GetPlayerSkillTreeNodes(const int32 ProfileId) const;
	TArray<int32> GetActorSkillTreeNodes(const int32 ProfileId, const int32 PrivateItemId) const;

	FString ModifyPlayerProfileInventory(const int32 ProfileId, const TArray<int32>& NewItems);
	FGameplayTag GetPlayerPresetSlot(const int32 ProfileId, const int32 PrivateItemId) const;
	FGameplayTag GetActorPresetSlot(const int32 ProfileId, const int32 PrivateItemId) const;
	void MakePlayerProfileId(const APlayerState* PlayerState, const FAVVMPlayerProfile& NewPlayerProfile);
	void MakePlayerPresetId(const APlayerState* PlayerState, const FAVVMPlayerPreset& NewPlayerPreset);
	
	// @gdemers Post-end representation of a player on server. timestamp their gameplay earnings
	// and progression before any have the change to leave the game.
	FString GetPlayersOnMatchEnd(const TArray<APlayerState*>& PlayerStates) const;

	UPROPERTY(Transient, BlueprintReadOnly)
	FAVVMBackendSessionPayload SessionPayload{};

private:
	void AddPlayer(const APlayerController* NewPlayer, FString&& UniqueNetId);
	void RemovePlayer(const FString& UniqueNetId);
	bool IsPlayerPresent(const APlayerState* PlayerState) const;
	virtual int32 ResolveNewPlayerConnection(const FString& UniqueNetId);
	virtual void CleanupOldPlayerConnection(const int32 PlayerConnectionId);
};
