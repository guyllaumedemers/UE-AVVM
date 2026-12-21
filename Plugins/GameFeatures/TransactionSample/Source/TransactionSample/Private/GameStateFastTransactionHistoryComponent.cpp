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
#include "GameStateFastTransactionHistoryComponent.h"

#include "AVVMGameState.h"
#include "AVVMLogger.h"
#include "AVVMNotificationSubsystem.h"
#include "AVVMPlayerState.h"
#include "TransactionSampleModule.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Payloads/AVVMPrimitivePayloads.h"
#include "Tags/AVVMGameplayTags.h"

bool FClientFastTransactionDecompilation::operator==(const FClientFastTransactionDecompilation& Rhs) const
{
	return (UniqueNetId == Rhs.UniqueNetId) &&
			(ArrayIndex == Rhs.ArrayIndex);
}

UGameStateFastTransactionHistoryComponent::UGameStateFastTransactionHistoryComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bAllowTickBatching = false;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
	SetIsReplicatedByDefault(true);

	bReplicateUsingRegisteredSubObjectList = true;
}

void UGameStateFastTransactionHistoryComponent::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;

	DOREPLIFETIME_WITH_PARAMS_FAST(UGameStateFastTransactionHistoryComponent, PerPlayerTransactions, Params)
	DOREPLIFETIME_WITH_PARAMS_FAST(UGameStateFastTransactionHistoryComponent, ClientDecompilation, Params);
}

void UGameStateFastTransactionHistoryComponent::BeginPlay()
{
	Super::BeginPlay();

	auto* Outer = GetTypedOuter<AAVVMGameState>();
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")))
	{
		return;
	}

	AVVM_LOGGER_LOG(LogTransactionSample,
	                Outer,
	                Outer,
	                TEXT("Adding %s."),
	                *GetNameSafe(UGameStateFastTransactionHistoryComponent::StaticClass()));

	OwningOuter = Outer;

	FAVVMOnChannelNotifiedSingleCastDelegate Callback;
	Callback.BindDynamic(this, &UGameStateFastTransactionHistoryComponent::OnPlayerStateAddedOrRemoved);

	FAVVMObserverContextArgs ContextArgs;
	ContextArgs.ChannelTag = TAG_AVVMGAMEPLAY_GAMESTATE_ONPLAYERSTATE_ADDED_OR_REMOVED;
	ContextArgs.Callback = Callback;
	UAVVMNotificationSubsystem::Static_RegisterObserver(this, ContextArgs);

	for (const auto& NewPlayerState : Outer->PlayerArray)
	{
		OnPlayerStateAddedOrRemoved(FAVVMNotificationPayload::Make<FAVVMPlayerStatePayload>(NewPlayerState, true));
	}
}

void UGameStateFastTransactionHistoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	PerPlayerTransactions.Reset();

	AVVM_LOGGER_LOG(LogTransactionSample,
	                OwningOuter.Get(),
	                OwningOuter.Get(),
	                TEXT("Removing %s."),
	                *GetNameSafe(UGameStateFastTransactionHistoryComponent::StaticClass()));

	FAVVMObserverContextArgs ContextArgs;
	ContextArgs.ChannelTag = TAG_AVVMGAMEPLAY_GAMESTATE_ONPLAYERSTATE_ADDED_OR_REMOVED;
	UAVVMNotificationSubsystem::Static_UnregisterObserver(this, ContextArgs);
}

const TArray<FAVVMGameplayTagStackObjectFastArray>& UGameStateFastTransactionHistoryComponent::Static_GetFastTransactionObjects(const UObject* WorldContextObject)
{
	static const TArray<FAVVMGameplayTagStackObjectFastArray> Empty{};
	const auto* FastTransactionHistory = UGameStateFastTransactionHistoryComponent::GetActorComponent(WorldContextObject);
	return IsValid(FastTransactionHistory) ? FastTransactionHistory->GetFastTransactionObjects() : Empty;
}

FAVVMGameplayTagStackObjectFastArray UGameStateFastTransactionHistoryComponent::Static_GetFastLookupFromPlayerState(const UObject* WorldContextObject,
                                                                                                                    const AAVVMPlayerState* PlayerState)
{
	static const FAVVMGameplayTagStackObjectFastArray Empty{};
	const auto* Result = IsValid(PlayerState) ? Static_GetFastLookup(WorldContextObject, PlayerState->GetUniqueId()) : nullptr;
	return (Result != nullptr) ? *Result : Empty;
}

FAVVMGameplayTagStackObject UGameStateFastTransactionHistoryComponent::Static_GetFastLookupTagStateFromPlayerState(const UObject* WorldContextObject,
                                                                                                                   const AAVVMPlayerState* PlayerState,
                                                                                                                   const FGameplayTag& Tag)
{
	static const FAVVMGameplayTagStackObject Empty{};
	const auto* Result = IsValid(PlayerState) ? Static_GetFastLookupTag(WorldContextObject, PlayerState->GetUniqueId(), Tag) : nullptr;
	return (Result != nullptr) ? *Result : Empty;
}

const FAVVMGameplayTagStackObjectFastArray* UGameStateFastTransactionHistoryComponent::Static_GetFastLookup(const UObject* WorldContextObject,
                                                                                                            const FUniqueNetIdRepl& UniqueNetId)
{
	const auto* FastTransactionHistory = UGameStateFastTransactionHistoryComponent::GetActorComponent(WorldContextObject);
	return IsValid(FastTransactionHistory) ? FastTransactionHistory->GetFastLookup(UniqueNetId) : nullptr;
}

const FAVVMGameplayTagStackObject* UGameStateFastTransactionHistoryComponent::Static_GetFastLookupTag(const UObject* WorldContextObject,
                                                                                                      const FUniqueNetIdRepl& UniqueNetId,
                                                                                                      const FGameplayTag& Tag)
{
	const auto* FastTransactionHistory = UGameStateFastTransactionHistoryComponent::GetActorComponent(WorldContextObject);
	return IsValid(FastTransactionHistory) ? FastTransactionHistory->GetFastLookupTag(UniqueNetId, Tag) : nullptr;
}

int32 UGameStateFastTransactionHistoryComponent::Static_ModifyTransaction(const UObject* WorldContextObject,
                                                                          const FUniqueNetIdRepl& PlayerUniqueId,
                                                                          const FGameplayTag& Tag,
                                                                          const int32 DeltaValue,
                                                                          const bool bHasAuthority)
{
	auto* FastTransactionHistory = UGameStateFastTransactionHistoryComponent::GetActorComponent(WorldContextObject);
	return IsValid(FastTransactionHistory) ? FastTransactionHistory->ModifyTransaction(PlayerUniqueId, Tag, DeltaValue, bHasAuthority) : INDEX_NONE;
}

UGameStateFastTransactionHistoryComponent* UGameStateFastTransactionHistoryComponent::GetActorComponent(const UObject* WorldContextObject)
{
	static TWeakObjectPtr<UGameStateFastTransactionHistoryComponent> TransactionHistory = nullptr;
	if (TransactionHistory.IsValid())
	{
		return TransactionHistory.Get();
	}

	const AGameStateBase* GameState = UGameplayStatics::GetGameState(WorldContextObject);
	if (IsValid(GameState))
	{
		TransactionHistory = GameState->GetComponentByClass<UGameStateFastTransactionHistoryComponent>();
	}

	return TransactionHistory.Get();
}

const TArray<FAVVMGameplayTagStackObjectFastArray>& UGameStateFastTransactionHistoryComponent::GetFastTransactionObjects() const
{
	return PerPlayerTransactions;
}

const FAVVMGameplayTagStackObjectFastArray* UGameStateFastTransactionHistoryComponent::GetFastLookup(const FUniqueNetIdRepl& UniqueNetId) const
{
	return FastLookup.Contains(UniqueNetId) ? *FastLookup.Find(UniqueNetId) : nullptr;
}

const FAVVMGameplayTagStackObject* UGameStateFastTransactionHistoryComponent::GetFastLookupTag(const FUniqueNetIdRepl& UniqueNetId, const FGameplayTag& Tag) const
{
	if (FastLookup.Contains(UniqueNetId))
	{
		const auto* SearchResult = FastLookup[UniqueNetId];
		return (SearchResult != nullptr) ? SearchResult->GetFastLookupTag(Tag) : nullptr;
	}
	else
	{
		return nullptr;
	}
}

int32 UGameStateFastTransactionHistoryComponent::ModifyTransaction(const FUniqueNetIdRepl& PlayerUniqueId,
                                                                   const FGameplayTag& Tag,
                                                                   const int32 DeltaValue,
                                                                   const bool bHasAuthority)
{
	if (!ensureAlwaysMsgf(PlayerUniqueId.IsValid(),
	                      TEXT("Attempting PlayerUniqueId access too early")))
	{
		return INDEX_NONE;
	}

	FAVVMGameplayTagStackObjectFastArray** SearchResult = FastLookup.Find(PlayerUniqueId);
	if ((SearchResult == nullptr) && bHasAuthority)
	{
		MARK_PROPERTY_DIRTY_FROM_NAME(UGameStateFastTransactionHistoryComponent, PerPlayerTransactions, this);
		auto& Value = PerPlayerTransactions.Add_GetRef(FAVVMGameplayTagStackObjectFastArray{});

		MARK_PROPERTY_DIRTY_FROM_NAME(UGameStateFastTransactionHistoryComponent, ClientDecompilation, this);
		auto& DecompValue = ClientDecompilation.Add_GetRef(FClientFastTransactionDecompilation{PlayerUniqueId, PerPlayerTransactions.Num() - 1});

		if (Tag.IsValid())
		{
			Value.Modify(Tag, DeltaValue, bHasAuthority);
		}

		ReverseFastLookup.Add(&Value, &DecompValue);
		FastLookup.Add(PlayerUniqueId, &Value);
	}
	else if (SearchResult == nullptr)
	{
		AVVM_LOGGER_LOG(LogTransactionSample,
		                OwningOuter.Get(),
		                OwningOuter.Get(),
		                TEXT("Attempting to access %s from Client before initial FLightweightTransactionObject replication."),
		                *Tag.ToString());
	}
	else if ((*SearchResult) != nullptr)
	{
		if (bHasAuthority)
		{
			MARK_PROPERTY_DIRTY_FROM_NAME(UGameStateFastTransactionHistoryComponent, PerPlayerTransactions, this);
		}

		return (*SearchResult)->Modify(Tag, DeltaValue, bHasAuthority);
	}

	return DeltaValue;
}

void UGameStateFastTransactionHistoryComponent::OnPlayerStateAddedOrRemoved(const TInstancedStruct<FAVVMNotificationPayload>& NewPayload)
{
	const auto* Payload = NewPayload.GetPtr<FAVVMPlayerStatePayload>();
	if (!ensureAlwaysMsgf(Payload != nullptr,
	                      TEXT("Payload couldnt be casted to FAVVMPlayerStatePayload type")))
	{
		return;
	}

	auto* NewPlayerState = const_cast<AAVVMPlayerState*>(Cast<AAVVMPlayerState>(Payload->PlayerState.Get()));
	if (!ensureAlwaysMsgf(IsValid(NewPlayerState),
	                      TEXT("Failed to access PlayerState.")))
	{
		return;
	}

	const auto UniqueNetIdRef = NewPlayerState->GetUniqueId();
	if (!UniqueNetIdRef.IsValid() && !NewPlayerState->GetOnSetPlayerUniqueNetIdDelegate().IsBoundToObject(this))
	{
		NewPlayerState->GetOnSetPlayerUniqueNetIdDelegate().AddUObject(this, &UGameStateFastTransactionHistoryComponent::OnPlayerUniqueNetIdReady);
		return;
	}

	if (Payload->bWasAddedOrRemoved)
	{
		OnPlayerUniqueNetIdReady(UniqueNetIdRef);
	}
	else if ((GetOwnerRole() == ROLE_Authority) && bShouldReleasePlayerStatisticsOnEarlyLeave)
	{
		OnPlayerUniqueNetIdLeaving(UniqueNetIdRef);
	}
}

void UGameStateFastTransactionHistoryComponent::OnPlayerUniqueNetIdReady(const FUniqueNetIdRepl& UniqueNetIdRepl)
{
	if (!ensureAlwaysMsgf(UniqueNetIdRepl.IsValid(),
	                      TEXT("Attempting to access UniqueNetId while waiting for its initialization.")))
	{
		return;
	}

	ModifyTransaction(UniqueNetIdRepl,
	                  FGameplayTag::EmptyTag,
	                  0,
	                  (GetOwnerRole() == ROLE_Authority));
}

void UGameStateFastTransactionHistoryComponent::OnPlayerUniqueNetIdLeaving(const FUniqueNetIdRepl& UniqueNetIdRepl)
{
	auto* SearchResult = FastLookup.Find(UniqueNetIdRepl);
	if (!ensureAlwaysMsgf(SearchResult != nullptr,
	                      TEXT("Player was never registered, or already removed.")))
	{
		return;
	}

	const auto* const* DecompValue = ReverseFastLookup.Find(*SearchResult);
	if (!ensureAlwaysMsgf(DecompValue != nullptr,
	                      TEXT("Player could not find a decompilation object.")))
	{
		return;
	}

	const int32 DecompRemovalIndex = ClientDecompilation.IndexOfByKey(**DecompValue);
	if (ensureAlwaysMsgf(DecompRemovalIndex != INDEX_NONE, TEXT("Failed to access Decomp Array Index.")))
	{
		MARK_PROPERTY_DIRTY_FROM_NAME(UGameStateFastTransactionHistoryComponent, ClientDecompilation, this);
		ClientDecompilation.RemoveAtSwap(DecompRemovalIndex);
	}

	MARK_PROPERTY_DIRTY_FROM_NAME(UGameStateFastTransactionHistoryComponent, PerPlayerTransactions, this);
	const int32 PlayerTransactionArrayIndex = (*DecompValue)->ArrayIndex;
	if (ensureAlwaysMsgf(PlayerTransactionArrayIndex != INDEX_NONE, TEXT("Failed to access Player Transaction Array Index.")))
	{
		MARK_PROPERTY_DIRTY_FROM_NAME(UGameStateFastTransactionHistoryComponent, PerPlayerTransactions, this);
		PerPlayerTransactions.RemoveAtSwap(PlayerTransactionArrayIndex);
	}

	ReverseFastLookup.Remove(*SearchResult);
	FastLookup.Remove(UniqueNetIdRepl);
}

void UGameStateFastTransactionHistoryComponent::OnRep_OnPerPlayerTransactionsResize()
{
	for (auto& FastTransactionObject : PerPlayerTransactions)
	{
		if (!FastTransactionObject.OnGameplayTagStackObjectChanged.IsBoundToObject(this))
		{
			FastTransactionObject.OnGameplayTagStackObjectChanged.AddUObject(this, &UGameStateFastTransactionHistoryComponent::OnGameplayTagStackObjectChanged);
		}

		if (!FastTransactionObject.OnGameplayTagStackObjectRemoved.IsBoundToObject(this))
		{
			FastTransactionObject.OnGameplayTagStackObjectRemoved.AddUObject(this, &UGameStateFastTransactionHistoryComponent::OnGameplayTagStackObjectRemoved);
		}
	}
}

void UGameStateFastTransactionHistoryComponent::OnRep_OnClientDecompilationModified()
{
	for (const auto& DecompiledTransaction : ClientDecompilation)
	{
		if (ensureAlwaysMsgf(PerPlayerTransactions.IsValidIndex(DecompiledTransaction.ArrayIndex),
		                     TEXT("Out-of-Order access.")))
		{
			ReverseFastLookup.FindOrAdd(&PerPlayerTransactions[DecompiledTransaction.ArrayIndex], &DecompiledTransaction);
			FastLookup.FindOrAdd(DecompiledTransaction.UniqueNetId, &PerPlayerTransactions[DecompiledTransaction.ArrayIndex]);
		}
	}
}

void UGameStateFastTransactionHistoryComponent::OnGameplayTagStackObjectChanged(const FAVVMGameplayTagStackObjectFastArray* FastArray,
                                                                                const FGameplayTag& Tag,
                                                                                const int32 NewValue) const
{
	const auto* const* DecompValue = ReverseFastLookup.Find(FastArray);
	if (!ensureAlwaysMsgf(DecompValue != nullptr, TEXT("Failed to retrieve valid Decompilation Value")) ||
		!ensureAlwaysMsgf(((*DecompValue) != nullptr), TEXT("Decomp value was nullptr.")))
	{
		return;
	}

	FAVVMNotificationContextArgs ContextArgs;
	ContextArgs.ChannelTag = Tag;
	ContextArgs.Payload = FAVVMNotificationPayload::Make<FAVVMInt32Payload>(NewValue);
	ContextArgs.Target = UGameplayStatics::GetPlayerStateFromUniqueNetId(this, (*DecompValue)->UniqueNetId);
	UAVVMNotificationSubsystem::Static_BroadcastChannel(this, ContextArgs);
}

void UGameStateFastTransactionHistoryComponent::OnGameplayTagStackObjectRemoved(const FAVVMGameplayTagStackObjectFastArray* FastArray,
                                                                                const FGameplayTag& Tag) const
{
	const auto* const* DecompValue = ReverseFastLookup.Find(FastArray);
	if (!ensureAlwaysMsgf(DecompValue != nullptr, TEXT("Failed to retrieve valid Decompilation Value")) ||
		!ensureAlwaysMsgf(((*DecompValue) != nullptr), TEXT("Decomp value was nullptr.")))
	{
		return;
	}

	FAVVMNotificationContextArgs ContextArgs;
	ContextArgs.ChannelTag = Tag;
	ContextArgs.Payload = {};
	ContextArgs.Target = UGameplayStatics::GetPlayerStateFromUniqueNetId(this, (*DecompValue)->UniqueNetId);
	UAVVMNotificationSubsystem::Static_BroadcastChannel(this, ContextArgs);
}
