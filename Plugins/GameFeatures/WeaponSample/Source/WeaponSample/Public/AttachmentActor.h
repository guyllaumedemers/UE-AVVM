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

#include "AbilitySystemInterface.h"
#include "AVVMDoesActorSupportAnimationInterruption.h"
#include "AVVMDoesActorSupportInstanceIdentifier.h"
#include "AVVMDoesActorSupportStateBinding.h"
#include "AVVMModularActor.h"
#include "AVVMSocketTargetingHelper.h"
#include "GameplayTags.h"
#include "Ability/AVVMAttributeSet.h"
#include "GameFramework/Actor.h"

#include "AttachmentActor.generated.h"

struct FStreamableHandle;

/**
 *	Class description:
 *	
 *	FAttachmentSocketTargetingHelper is a context struct that defines how an attachment should socket itself based
 *	on the known root actor (i.e ACharacter).
 */
USTRUCT(BlueprintType)
struct WEAPONSAMPLE_API FAttachmentSocketTargetingHelper : public FAVVMSocketTargetingHelper
{
	GENERATED_BODY()

	virtual AActor* GetDesiredTypedInner(AActor* Src, AActor* Target) const override;
};

/**
 *	Class description:
 *	
 *	FAttachmentActorSparseData is a Shared representation of a class object immutable data. It reduces memory footprint
 *	by removing the need to allocate that data on instanced class object, and instead reference the shared memory.
 */
USTRUCT(BlueprintType)
struct WEAPONSAMPLE_API FAttachmentActorSparseData
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(GetByRef))
	TSubclassOf<UAnimInstance> LinkedAnimInstanceClass = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(GetByRef))
	bool bShouldSwapGameplayEffectOnBeginPlay{true};

	// @gdemers maybe grant an ability, or apply some passive effect to the asc owning outer.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(GetByRef))
	TSoftClassPtr<UGameplayEffect> AttachmentGameplayEffectClass = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(GetByRef, InlineEditConditionToggle))
	bool bDoesAllowDefiningAttachmentSlotTag{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(GetByRef, Categories="InventorySample.Attachment.Slot", EditCondition="bDoesAllowDefiningAttachmentSlotTag"))
	FGameplayTag AttachmentSlotTag{FGameplayTag::EmptyTag};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(GetByRef, InlineEditConditionToggle))
	bool bDoesAllowDefiningSocketName{false};

	// @gdemers This property handles the attachment to a socket when the element is built-in the owning triggering actors.
	// This imply that the attachment arent part of the inventory system. They are baked into the representation of its owning actor, and attached at runtime (like a Gun blueprint).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(GetByRef, EditCondition="bDoesAllowDefiningSocketName"))
	FName SocketName{NAME_None};
};

/**
 *	Class description:
 *
 *	AAttachmentActor is an attachment system that extends the Outer Actor and can be invalidated
 *	during Unequip phase if required (since they are children of the actor with Authoritative state).
 */
UCLASS(Abstract, SparseClassDataTypes="AttachmentActorSparseData")
class WEAPONSAMPLE_API AAttachmentActor : public AAVVMModularActor,
                                          public IAbilitySystemInterface,
                                          public IAVVMDoesOwnAttributeSet,
                                          public IAVVMDoesActorSupportAnimationInterruption,
                                          public IAVVMDoesActorSupportDeferredSocketParenting,
                                          public IAVVMDoesActorSupportInstanceIdentifier,
                                          public IAVVMDoesActorSupportStateBinding
{
	GENERATED_BODY()

public:
	AAttachmentActor(const FObjectInitializer& ObjectInitializer);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;

#if WITH_EDITOR
	// ~ This function transfers existing data into FMySparseClassData.
	virtual void MoveDataToSparseClassDataStruct() const override;
#endif // WITH_EDITOR

	// @gdemers IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	// @gdemers IAVVMDoesOwnAttributeSet
	virtual const UAttributeSet* GetAttributeSet_Implementation() const override;
	virtual void SetAttributeSet_Implementation(const UAttributeSet* NewAttributeSet) override;

	// @gdemers IAVVMDoesActorSupportDeferredSocketParenting
	virtual TInstancedStruct<FAVVMSocketTargetingHelper> GetSocketHelper_Implementation() const override;
	virtual void DeferredSocketParenting_Implementation(const FAVVMSocketTargetingDeferralContextArgs& ContextArgs) override;
	virtual void Attach_Implementation(AActor* Target, const FGameplayTag& NewItemAttachmentSlotTag, const FName NewSocketName) override;
	virtual void Detach_Implementation() override;
	
	// @gdemers IAVVMDoesActorSupportStateBinding
	virtual void Bind_Implementation() override;
	virtual void Unbind_Implementation() override;
	
	// @gdemers IAVVMDoesActorSupportAnimationInterruption
	virtual void Restart_Implementation() override;
	virtual void Pause_Implementation() override;
	virtual void Resume_Implementation() override;
	virtual void Flush_Implementation() override;

protected:
	UFUNCTION()
	void OnSocketParentingDeferred(AActor* Parent,
	                               AActor* Target,
	                               const FAVVMSocketTargetingDeferralContextArgs ContextArgs);

	UFUNCTION(Server, Reliable)
	void Server_SwapGameplayEffect(const bool bIsActive);
	
	void RegisterGameplayEffect();
	void UnRegisterGameplayEffect();

	UFUNCTION()
	void OnAttachmentGameplayEffectClassAcquired();

	UPROPERTY(Transient, BlueprintReadOnly, Replicated)
	TObjectPtr<const UAttributeSet> OwnedAttributeSet = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly)
	TWeakObjectPtr<const AActor> OwningOuter = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly)
	FGameplayTag OwningSocketSlotTag{FGameplayTag::EmptyTag};

	UPROPERTY(Transient, BlueprintReadOnly)
	TArray<FActiveGameplayEffectHandle> ActiveGameplayEffectHandles{};

	TSharedPtr<FStreamableHandle> StreamableHandle = nullptr;
	FDelegateHandle DeferredSocketParentingDelegateHandle{};

private:
	FGameplayTag GetConditionalAttachmentSlotTag() const;
	FName GetConditionalSocketName() const;
	friend class UAttachmentManagerComponent;

#if WITH_EDITORONLY_DATA
	//~ These properties are moving out to the FMySparseClassData struct:
	UPROPERTY()
	TSubclassOf<UAnimInstance> LinkedAnimInstanceClass_DEPRECATED = nullptr;

	// @gdemers This property handles the attachment to a socket when the element is built-in the owning triggering actors.
	// This imply that the attachment arent part of the inventory system. They are baked into the representation of its owning actor, and attached at runtime (like a Gun blueprint).
	UPROPERTY()
	FName SocketName_DEPRECATED{NAME_None};
#endif
};
