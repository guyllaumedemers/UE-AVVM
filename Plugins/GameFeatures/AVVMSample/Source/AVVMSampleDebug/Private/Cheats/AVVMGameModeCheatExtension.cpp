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
#include "AVVMGameModeCheatExtension.h"

#include "AVVMGameplayModule.h"
#include "AVVMLogger.h"
#include <imgui.h>
#include "AVVMGameMode.h"
#include "Kismet/GameplayStatics.h"

void UAVVMGameModeCheatExtension::AddedToCheatManager_Implementation()
{
	AVVM_LOGGER_LOG(LogGameplay,
	                nullptr,
	                this,
	                TEXT("Adding %s."),
	                *GetNameSafe(UAVVMGameModeCheatExtension::StaticClass()));

	FAVVMImGuiModule::Get().GetDebuggerContext().AddDescriptor(this);
}

void UAVVMGameModeCheatExtension::RemovedFromCheatManager_Implementation()
{
	AVVM_LOGGER_LOG(LogGameplay,
	                nullptr,
	                this,
	                TEXT("Removing %s."),
	                *GetNameSafe(UAVVMGameModeCheatExtension::StaticClass()));

	FAVVMImGuiModule::Get().GetDebuggerContext().RemoveDescriptor(this);
}

void UAVVMGameModeCheatExtension::ForceMatchEnd()
{
	auto* GameMode = Cast<AAVVMGameMode>(UGameplayStatics::GetGameMode(this));
	if (IsValid(GameMode))
	{
		GameMode->SetCVarValue_ForceMatchEnding(true);
	}
}

void UAVVMGameModeCheatExtension::Draw()
{
	if (!ImGui::CollapsingHeader("Cheats [GameMode]"))
	{
		return;
	}

	ImGui::Text("GameMode");
	ImGui::Separator();

	ImGui::BeginGroup();

	if (ImGui::Button("ForceMatchEnd"))
	{
		SERVER_EXECUTE_CHEAT("ForceMatchEnd");
	}

	ImGui::EndGroup();
}
