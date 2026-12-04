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

using UnrealBuildTool;

public class AVVMGameplay : ModuleRules
{
	public AVVMGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.NoPCHs;
		bUseUnity = false;
		bWarningsAsErrors = true;
		
		SetupIrisSupport(Target);

		if (Target.bBuildDeveloperTools)
		{
			// @gdemers We may want to disable this whenever a project
			// has their own backend setup.
			PrivateDefinitions.AddRange(
				new string[]
				{
					"WITH_SIMULATED_BACKEND"
				});
		}

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(
				new string[]
				{
					"UnrealEd",
				});
		}

		if (Target.WithAutomationTests)
		{
			PublicDependencyModuleNames.AddRange(
				new string[]
				{
					"FunctionalTesting",
				});
		}

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"AVVM",
				"AVVMOnline",
				"CommonGame",
				"CommonUI",
				"Core",
				"CoreUObject",
				"DataRegistry",
				"DeveloperSettings",
				"Engine",
				"EnhancedInput",
				"GameFeatures",
				"GameplayAbilities",
				"GameplayTags",
				"GameplayTasks",
				"IrisCore",
				"ModularGameplayActors",
				"ModelViewViewModel",
				"NetCore",
				"Niagara"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"AVVMToolkit",
				"ModularGameplay",
				"UIExtension",
				"UMG"
			}
		);
	}
}