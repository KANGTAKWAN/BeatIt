#include "Player/GA_PlayerAbilityBase.h"

#include "Player/BeatItPlayerCharacter.h"
#include "GAS/BeatItAttributeSet.h"
#include "GAS/BeatItGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"

UGA_PlayerAbilityBase::UGA_PlayerAbilityBase()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;

	ActivationOwnedTags.AddTag(BeatItTags::State_Action);
	ActivationBlockedTags.AddTag(BeatItTags::State_Action);
	ActivationBlockedTags.AddTag(BeatItTags::State_Stagger);
	ActivationBlockedTags.AddTag(BeatItTags::State_Dead);
}

bool UGA_PlayerAbilityBase::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (StaminaCost <= 0.f)
	{
		return true;
	}
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return ASC && ASC->GetNumericAttribute(UBeatItAttributeSet::GetStaminaAttribute()) > 0.f;
}

void UGA_PlayerAbilityBase::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (StaminaCost <= 0.f || !ActorInfo)
	{
		return;
	}
	if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
	{
		ASC->ApplyModToAttribute(UBeatItAttributeSet::GetStaminaAttribute(), EGameplayModOp::Additive, -StaminaCost);
	}
	if (ABeatItPlayerCharacter* Player = Cast<ABeatItPlayerCharacter>(ActorInfo->AvatarActor.Get()))
	{
		Player->NotifyStaminaSpent();
	}
}

ABeatItPlayerCharacter* UGA_PlayerAbilityBase::GetPlayer() const
{
	return Cast<ABeatItPlayerCharacter>(GetAvatarActorFromActorInfo());
}

void UGA_PlayerAbilityBase::StartTimer(float Delay, TFunction<void()> Callback)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (Delay <= 0.f)
	{
		Callback();
		return;
	}
	FTimerHandle& Handle = Timers.AddDefaulted_GetRef();
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, MoveTemp(Callback)), Delay, false);
}

void UGA_PlayerAbilityBase::FinishAbility()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
}

void UGA_PlayerAbilityBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		for (FTimerHandle& Timer : Timers)
		{
			World->GetTimerManager().ClearTimer(Timer);
		}
	}
	Timers.Reset();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
