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
#include "Misc/AutomationTest.h"

#include "AutomatedTestTeamActor.h"
#include "AVVMWorldSetting.h"
#include "GameStateTeamComponent.h"
#include "NonReplicatedPlayerStateTeamComponent.h"
#include "TeamObject.h"
#include "Tags/TeamTags.h"
#include "Tests/AutomationCommon.h"
#include "Tests/NetTestHelpers.h"

/**
 *	Class description:
 *
 *	TeamSampleTest is an Automated Test running validation on system feature.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(TeamSampleTest, "AutomatedTest.CustomGroup.TeamSampleTest", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool TeamSampleTest::RunTest(const FString& Parameters)
{
	UE::Net::FTestWorlds TestWorlds(TEXT("/Engine/Maps/Entry"), TEXT("/Script/TeamSampleAutomatedTest.TeamNetTestGameMode"), EReplicationSystem::Iris);

	UWorld* ServerWorld = TestWorlds.Server.GetWorld();
	UTEST_NOT_NULL(TEXT("Server expect a valid UWorld"), ServerWorld);

	const bool bDoesHaveValidWorldSetting = TestWorlds.TickAllUntil([&]() { return IsValid(ServerWorld->GetWorldSettings()); },
	                                                                TestWorlds.GetTickDeltaSeconds(),
	                                                                120);

	UTEST_TRUE(TEXT("Server is expected to have Valid World Setting"), bDoesHaveValidWorldSetting);

	auto* WorldSetting = Cast<AAVVMWorldSetting>(ServerWorld->GetWorldSettings());
	UTEST_NOT_NULL(TEXT("Server expect a valid AVVM WorldSetting"), WorldSetting);

	const bool bDoesHaveValidTeamRule = TestWorlds.TickAllUntil([&]() { return IsValid(WorldSetting->GetRule(TAG_WORLD_RULE_TEAM)); },
	                                                            TestWorlds.GetTickDeltaSeconds(),
	                                                            120);

	UTEST_TRUE(TEXT("Server is expected to have Valid TeamRule"), bDoesHaveValidTeamRule);

	const auto CreateAndValidateClient = [&](const int32 ClientIndex)
	{
		const bool bHasClientConnection = TestWorlds.CreateAndConnectClient();
		UTEST_TRUE(TEXT("Client is expected to be Valid"), bHasClientConnection);

		const int32 ClientId{TestWorlds.FindClientIdFromWorld(TestWorlds.Clients[ClientIndex].GetWorld())};
		UTEST_NOT_EQUAL(TEXT("Client is expected have Valid Id"), ClientId, static_cast<int32>(INDEX_NONE));

		const bool bDoesServerHasPC = TestWorlds.TickAllUntil([&]() { return IsValid(UGameplayStatics::GetPlayerController(ServerWorld, ClientIndex)); },
		                                                      TestWorlds.GetTickDeltaSeconds(),
		                                                      120);

		UTEST_TRUE(TEXT("Server expect a valid APlayerController"), bDoesServerHasPC);

		auto* ServerPC = UGameplayStatics::GetPlayerController(ServerWorld, ClientIndex);
		UTEST_TRUE(TEXT("Server expect to replicate APlayerController"), TestWorlds.IsServerObjectReplicated(ServerPC));

		const bool bDoesServerHasPlayerState = TestWorlds.TickAllUntil([&]() { return IsValid(ServerPC->GetPlayerState<APlayerState>()); },
		                                                               TestWorlds.GetTickDeltaSeconds(),
		                                                               120);

		UTEST_TRUE(TEXT("Server expect a valid APlayerState"), bDoesServerHasPlayerState);

		auto* ServerPlayerState = ServerPC->GetPlayerState<APlayerState>();
		UTEST_TRUE(TEXT("Server expect to replicate APlayerState"), TestWorlds.IsServerObjectReplicated(ServerPlayerState));

		const bool bDoesClientOwnPlayerState = TestWorlds.TickAllUntil([&]() { return TestWorlds.DoesReplicatedObjectExistOnClient(ServerPlayerState, ClientId); },
		                                                               TestWorlds.GetTickDeltaSeconds(),
		                                                               120);

		UTEST_TRUE(TEXT("Replicated actor should exist on client"), bDoesClientOwnPlayerState);

		auto* ClientPlayerState = TestWorlds.FindReplicatedObjectOnClient<APlayerState>(ServerPlayerState, ClientId);
		UTEST_NOT_NULL(TEXT("Client replicated actor instance should be found"), ClientPlayerState);

		const bool bIsPlayerUniqueNetIdReplicated = TestWorlds.TickAllUntil([&]() { return ClientPlayerState->GetUniqueId().IsValid() && (ClientPlayerState->GetUniqueId() == ServerPlayerState->GetUniqueId()); },
		                                                                    TestWorlds.GetTickDeltaSeconds(),
		                                                                    120);

		UTEST_TRUE(TEXT("Replicated actor should own a valid PlayerUniqueNetId on client"), bIsPlayerUniqueNetIdReplicated);
		return true;
	};

	UTEST_TRUE(TEXT("Failed to run Client 0"), CreateAndValidateClient(0));
	UTEST_TRUE(TEXT("Failed to run Client 1"), CreateAndValidateClient(1));

	const auto* ServerGameState = UGameplayStatics::GetGameState(ServerWorld);
	UTEST_NOT_NULL(TEXT("Server expect a valid GameState"), ServerGameState);

	const auto* GameStateTeamComponent = ServerGameState->GetComponentByClass<UGameStateTeamComponent>();
	UTEST_NOT_NULL(TEXT("Server expect a valid TeamComponent on the GameState"), GameStateTeamComponent);

	const bool bAreTeamConfigured = TestWorlds.TickAllUntil([&]() { return !GameStateTeamComponent->GetTeamObjects().IsEmpty(); },
	                                                        TestWorlds.GetTickDeltaSeconds(),
	                                                        120);

	UTEST_TRUE(TEXT("Clients should each be assigned a team"), bAreTeamConfigured);

	const auto CheckClientTeam = [&](const int32 ClientIndex)
	{
		auto* ServerPC = UGameplayStatics::GetPlayerController(ServerWorld, ClientIndex);
		auto* ServerPlayerState = ServerPC->GetPlayerState<ATeamNetTestReplicatedPlayerState>();
		UTEST_NOT_NULL(TEXT("Server reference the correct player state class"), ServerPlayerState);

		const auto* ServerNonReplicatedTeamComponent = ServerPlayerState->GetComponentByClass<UNonReplicatedPlayerStateTeamComponent>();
		UTEST_NOT_NULL(TEXT("Server has a valid player state team component reference."), ServerNonReplicatedTeamComponent);

		const bool bDoesServerReferenceATeam = TestWorlds.TickAllUntil([&]() { return IsValid(UNonReplicatedPlayerStateTeamComponent::Static_GetTeamObject(ServerPlayerState)); },
		                                                               TestWorlds.GetTickDeltaSeconds(),
		                                                               120);

		UTEST_TRUE(TEXT("Failed to find a valid team reference on Server"), bDoesServerReferenceATeam);

		const int32 ClientId{TestWorlds.FindClientIdFromWorld(TestWorlds.Clients[ClientIndex].GetWorld())};
		const auto* ClientPlayerState = TestWorlds.FindReplicatedObjectOnClient<ATeamNetTestReplicatedPlayerState>(ServerPlayerState, ClientId);
		UTEST_NOT_NULL(TEXT("Client has a valid player state reference."), ClientPlayerState);

		const auto* ClientNonReplicatedTeamComponent = ClientPlayerState->GetComponentByClass<UNonReplicatedPlayerStateTeamComponent>();
		UTEST_NOT_NULL(TEXT("Client has a valid player state team component reference."), ClientNonReplicatedTeamComponent);

		const bool bDoesClientReferenceATeam = TestWorlds.TickAllUntil([&]() { return IsValid(UNonReplicatedPlayerStateTeamComponent::Static_GetTeamObject(ClientPlayerState)); },
		                                                               TestWorlds.GetTickDeltaSeconds(),
		                                                               120);

		UTEST_TRUE(TEXT("Failed to find a valid team reference on client"), bDoesClientReferenceATeam);
		return true;
	};

	UTEST_TRUE(TEXT("Failed to find team on Client 0"), CheckClientTeam(0));
	UTEST_TRUE(TEXT("Failed to find team on Client 1"), CheckClientTeam(1));

	return true;
}
