#pragma once

#include "Abilities/GameplayAbility.h"
#include "GameplayEffect.h"
#include "BIPlayerDanceAbility.generated.h"

class UAnimInstance;
class UAnimMontage;
struct FOnAttributeChangeData;

UCLASS()
class UBIPlayerDanceHealingEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UBIPlayerDanceHealingEffect();
};

UCLASS()
class UBIPlayerDanceAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UBIPlayerDanceAbility();

	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	void StartHealing(UAbilitySystemComponent& AbilitySystem, float HealFractionPerSecond);
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	void OnMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted);
	void OnHealthChanged(const FOnAttributeChangeData& Data);

	TWeakObjectPtr<UAnimInstance> DanceAnimInstance;
	TWeakObjectPtr<UAnimMontage> DanceMontage;
	FActiveGameplayEffectHandle HealingEffect;
	FDelegateHandle HealthChangedHandle;
};
