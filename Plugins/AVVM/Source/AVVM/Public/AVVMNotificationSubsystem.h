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
#include "StructUtils/InstancedStruct.h"
#include "Subsystems/WorldSubsystem.h"

#if !UE_BUILD_SHIPPING
#include "Misc/AutomationTest.h"
#endif

#include "AVVMNotificationSubsystem.generated.h"

struct FAVVMNotificationPayload;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAVVMOnChannelNotifiedMulticastDelegate, const TInstancedStruct<FAVVMNotificationPayload>&, Payload);
DECLARE_DYNAMIC_DELEGATE_OneParam(FAVVMOnChannelNotifiedSingleCastDelegate, const TInstancedStruct<FAVVMNotificationPayload>&, Payload);

/**
 *	Class description:
 *
 *	FAVVMObserverContextArgs encapsulate arguments of UAVVMNotificationSubsystem api for better code readability.
 */
USTRUCT(BlueprintType)
struct AVVM_API FAVVMObserverContextArgs
{
	GENERATED_BODY()

	UPROPERTY(Transient, BlueprintReadWrite)
	FGameplayTag ChannelTag{FGameplayTag::EmptyTag};

	UPROPERTY(Transient, BlueprintReadWrite)
	FAVVMOnChannelNotifiedSingleCastDelegate Callback{};
};

/**
 *	Class description:
 *
 *	FAVVMNotificationContextArgs encapsulate arguments of UAVVMNotificationSubsystem api for better code readability.
 */
USTRUCT(BlueprintType)
struct AVVM_API FAVVMNotificationContextArgs
{
	GENERATED_BODY()

	UPROPERTY(Transient, BlueprintReadWrite)
	FGameplayTag ChannelTag{FGameplayTag::EmptyTag};

	// @gdemers if no target is provided, we broadcast to all observers of the channel tag.
	UPROPERTY(Transient, BlueprintReadWrite)
	TWeakObjectPtr<const AActor> Target = nullptr;

	UPROPERTY(Transient, BlueprintReadWrite)
	TInstancedStruct<FAVVMNotificationPayload> Payload{};
};

/**
 *	Class description:
 *
 *	FAVVMNotificationPayload is base class for a notification Payload.
 */
USTRUCT(BlueprintType)
struct AVVM_API FAVVMNotificationPayload
{
	GENERATED_BODY()

	FAVVMNotificationPayload() = default;
	FAVVMNotificationPayload(const FAVVMNotificationPayload&) = default;
	FAVVMNotificationPayload(FAVVMNotificationPayload&&) noexcept = default;
	FAVVMNotificationPayload& operator=(const FAVVMNotificationPayload&) = default;
	FAVVMNotificationPayload& operator=(FAVVMNotificationPayload&&) noexcept = default;
	// @gdemers defining destructor alone would disable automatic move semantics. Even tho there's no
	// properties to mutate here, we need to define the above special member functions, otherwise container types reallocation
	// will result in using copy construct.
	virtual ~FAVVMNotificationPayload() = default;

	// @gdemers wrapper function template to avoid writing TInstancedStruct<FAVVMNotificationPayload>::Make<T>
	template <typename TChild, typename... TArgs>
	static TInstancedStruct<FAVVMNotificationPayload> Make(TArgs&&... Args);

	static TInstancedStruct<FAVVMNotificationPayload> Empty;
};

template <typename TChild, typename... TArgs>
TInstancedStruct<FAVVMNotificationPayload> FAVVMNotificationPayload::Make(TArgs&&... Args)
{
	return TInstancedStruct<FAVVMNotificationPayload>::Make<TChild>(Forward<TArgs>(Args)...);
}

template<> struct TBaseStructure<FAVVMNotificationPayload> 
{
	static AVVM_API UScriptStruct* Get(); 
};

/**
 *	Class description:
 *
 *	UAVVMNotificationSubsystem is a system that register/unregister Observers (i.e Presenter Objects) and notify them of a "Gameplay event" through Tag Channels. This system allow filtering
 *	of Actors so we can notify for a unique target or to all targets listening to the channel.
 *
 *	Here's an example of the expected tag format :
 *
 *		* ModuleName.ChannelName.PresenterClass.GameplayEventType
 */
UCLASS()
class AVVM_API UAVVMNotificationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, Category="AVVM|Events", meta=(HideSelfPin, DefaultToSelf="WorldContextObject"))
	static void Static_UnregisterObserver(const UObject* WorldContextObject,
	                                      const FAVVMObserverContextArgs& ObserverContext);

	UFUNCTION(BlueprintCallable, Category="AVVM|Events", meta=(HideSelfPin, DefaultToSelf="WorldContextObject"))
	static void Static_RegisterObserver(const UObject* WorldContextObject,
	                                    const FAVVMObserverContextArgs& ObserverContext);

	UFUNCTION(BlueprintCallable, Category="AVVM|Events", meta=(HideSelfPin, DefaultToSelf="WorldContextObject"))
	static void Static_BroadcastChannel(const UObject* WorldContextObject,
	                                    const FAVVMNotificationContextArgs& NotificationContext);

	UFUNCTION(BlueprintCallable, Category="AVVM|Events", meta=(HideSelfPin, DefaultToSelf="WorldContextObject"))
	static void Static_ExecuteDeferredNotifications(const UObject* WorldContextObject);

#if WITH_AUTOMATION_TESTS
	static int32 Static_GetChannelCount(const UObject* WorldContextObject,
	                                    const FGameplayTag& ChannelTag);

	static int32 Static_GetChannelsCount(const UObject* WorldContextObject);

	static void Static_ClearAllObservers(const UObject* WorldContextObject);
#endif

protected:
	static UAVVMNotificationSubsystem* Get(const UObject* WorldContextObject);
	
	struct FAVVMObservers
	{
		FAVVMObservers() = default;
		FAVVMObservers(const FAVVMObservers&) = default;
		FAVVMObservers(FAVVMObservers&&) noexcept = default;
		FAVVMObservers& operator=(const FAVVMObservers&) = default;
		FAVVMObservers& operator=(FAVVMObservers&&) noexcept = default;
		~FAVVMObservers();
		
		void Unregister(const AActor* Target);
		void Register(const AActor* Target, const FAVVMOnChannelNotifiedSingleCastDelegate& Callback);
		void BroadcastAll(const TInstancedStruct<FAVVMNotificationPayload>& Payload) const;
		void Broadcast(const AActor* Target, const TInstancedStruct<FAVVMNotificationPayload>& Payload) const;
		bool IsEmpty() const;

		TMap<TWeakObjectPtr<const AActor>, FAVVMOnChannelNotifiedSingleCastDelegate> Observers{};
	};

	struct FAVVObserversFilteringMechanism
	{
		FAVVObserversFilteringMechanism() = default;
		FAVVObserversFilteringMechanism(const FAVVObserversFilteringMechanism&) = default;
		FAVVObserversFilteringMechanism(FAVVObserversFilteringMechanism&&) noexcept = default;
		FAVVObserversFilteringMechanism& operator=(const FAVVObserversFilteringMechanism&) = default;
		FAVVObserversFilteringMechanism& operator=(FAVVObserversFilteringMechanism&&) noexcept = default;
		~FAVVObserversFilteringMechanism();
		
		void Unregister(const AActor* Target, const FGameplayTag& ChannelTag);
		void Register(const AActor* Target, const FGameplayTag& ChannelTag, const FAVVMOnChannelNotifiedSingleCastDelegate& Callback);
		void Broadcast(const FAVVMNotificationContextArgs& NotificationContext);
		void ExecuteDeferredNotifications();

		TMap<const FGameplayTag, FAVVMObservers> TagToObservers{};
		TArray<FAVVMNotificationContextArgs> PendingRequests{};
	};

	FAVVObserversFilteringMechanism ObserversFilteringMechanism{};
};

// @gdemers allow stripping symbols when building server target for dedicated server
#ifdef UE_AVVM_RUNNING_DEDICATED_SERVER

#ifndef UE_AVVM_NOTIFY
#define UE_AVVM_NOTIFY(WorldContextObject, ChannelTag, Target, Payload)
#endif

#ifndef UE_AVVM_NOTIFY_IF_LOCALLYCONTROLLED
#define UE_AVVM_NOTIFY_IF_LOCALLYCONTROLLED(WorldContextObject, ChannelTag, LocallyControlledActor, ActorBoundToChannel, Payload)
#endif

#else

#ifndef UE_AVVM_NOTIFY
#define UE_AVVM_NOTIFY(WorldContextObject, ChannelTag, ActorBoundToChannel, Payload)\
UAVVMNotificationSubsystem::Static_BroadcastChannel(WorldContextObject, FAVVMNotificationContextArgs{ChannelTag, ActorBoundToChannel, Payload});
#endif

#ifndef UE_AVVM_NOTIFY_IF_PC_LOCALLY_CONTROLLED
#define UE_AVVM_NOTIFY_IF_PC_LOCALLY_CONTROLLED(WorldContextObject, ChannelTag, PC, ActorBoundToChannel, Payload)\
if(IsValid(PC) && PC->IsLocalPlayerController()) { UAVVMNotificationSubsystem::Static_BroadcastChannel(WorldContextObject, FAVVMNotificationContextArgs{ChannelTag, ActorBoundToChannel, Payload}); }
#endif

#endif
