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
#include "AVVMWorldSetting.h"

#include "Engine/AssetManager.h"

const FGameplayTag& UAVVMWorldRule::GetRuleTag() const
{
	return RuleTag;
}

void AAVVMWorldSetting::BeginPlay()
{
	Super::BeginPlay();

	const TArray<FSoftObjectPath> RulePaths = GetProjectRulePaths();
	AsyncLoadProjectRules(RulePaths);
}

void AAVVMWorldSetting::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	StreamableHandle.Reset();
	RuntimeRules.Reset();
}

TSharedPtr<FStreamableHandle> AAVVMWorldSetting::AsyncLoadPluginRule(const TSoftClassPtr<UAVVMWorldRule>& RuleClass,
                                                                     const FStreamableDelegate& Callback) const
{
	return UAssetManager::Get().LoadAssetList({RuleClass.ToSoftObjectPath()}, Callback);
}

void AAVVMWorldSetting::SyncLoadPluginRule(const TSoftClassPtr<UAVVMWorldRule>& RuleClass,
                                           const FStreamableDelegate& Callback,
                                           TSharedPtr<FStreamableHandle>& OutHandle) const
{
	ON_SCOPE_EXIT { Callback.ExecuteIfBound(); };
	OutHandle = UAssetManager::GetStreamableManager().RequestSyncLoad({RuleClass.ToSoftObjectPath()});
}

const UAVVMWorldRule* AAVVMWorldSetting::GetRule(const FGameplayTag& RuleTag) const
{
	if (!RuleTag.IsValid())
	{
		return nullptr;
	}

	const bool bDoesContains = RuntimeRules.Contains(RuleTag);
	if (bDoesContains)
	{
		return RuntimeRules[RuleTag];
	}
	else
	{
		return nullptr;
	}
}

bool AAVVMWorldSetting::ShouldCreatePluginRule(const FGameplayTag& RuleTag) const
{
	return AllowedPluginRuleTags.Contains(RuleTag);
}

bool AAVVMWorldSetting::DoesProjectRuleClassExist(const UClass* BaseRuleClass) const
{
	if (!IsValid(BaseRuleClass))
	{
		return false;
	}

	bool bResult = false;
	for (const auto& [Tag, DerivedRuleClass] : ProjectRuleClassPerTag)
	{
		bResult |= (DerivedRuleClass.IsValid() ? DerivedRuleClass->IsChildOf(BaseRuleClass) : false);
	}

	return bResult;
}

TArray<FSoftObjectPath> AAVVMWorldSetting::GetProjectRulePaths() const
{
	TArray<FSoftObjectPath> SoftObjectPaths;
	for (const auto& [Tag, RuleClass] : ProjectRuleClassPerTag)
	{
		if (RuleClass.IsNull())
		{
			continue;
		}
		else
		{
			SoftObjectPaths.Add(RuleClass.ToSoftObjectPath());
		}
	}

	return SoftObjectPaths;
}

void AAVVMWorldSetting::AsyncLoadProjectRules(const TArray<FSoftObjectPath>& SoftObjectPaths)
{
	const auto CreateRules = [](const TWeakObjectPtr<AAVVMWorldSetting>& Caller)
	{
		if (!Caller.IsValid())
		{
			return;
		}

		TSharedPtr<FStreamableHandle> Handle = Caller->StreamableHandle;
		if (!Handle.IsValid())
		{
			return;
		}

		TArray<UObject*> OutResources;
		Handle->GetLoadedAssets(OutResources);

		for (UObject* Resource : OutResources)
		{
			auto* RuleClass = Cast<UClass>(Resource);
			if (!IsValid(RuleClass))
			{
				continue;
			}

			auto* Rule = NewObject<UAVVMWorldRule>(Caller.Get(), RuleClass);
			if (!IsValid(Rule))
			{
				continue;
			}

			TObjectPtr<const UAVVMWorldRule>& Out = Caller->RuntimeRules.FindOrAdd(Rule->GetRuleTag());
			Out = Rule;
		}
	};

	const auto Callback = FStreamableDelegate::CreateWeakLambda(this, CreateRules, TWeakObjectPtr(this));
	StreamableHandle = UAssetManager::Get().LoadAssetList(SoftObjectPaths, Callback);
}
