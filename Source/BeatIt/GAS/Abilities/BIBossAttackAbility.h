#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BIBossAttackAbility.generated.h"

class ABIBossCharacter;
class UAnimMontage;
class UBIBossAttackPattern;
class UBIRhythmSubsystem;
struct FBIBossPatternHit;

UCLASS()
class BEATIT_API UBIBossAttackAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UBIBossAttackAbility();

protected:
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	void ScheduleNextAttackBeat();
	void HandleAttackBeat(double CurrentBeat);
	void HandleBeatClockStopped();
	void UpdateSwingPose(double CurrentBeat);
	void PlaySwing(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target, double SecondsUntilHit);
	bool IsTargetInSwingRange(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, const APawn& Target) const;
	void ApplySwingHit(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target) const;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TObjectPtr<UBIBossAttackPattern> AttackPattern;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveSwingMontage;

	TWeakObjectPtr<ABIBossCharacter> BossCharacter;
	TWeakObjectPtr<APawn> AttackTarget;
	TWeakObjectPtr<UBIRhythmSubsystem> AttackRhythm;
	FDelegateHandle ClockStoppedHandle;
	FDelegateHandle BeatUpdateHandle;
	uint64 ScheduledBeatHandle = 0;
	double PatternStartBeat = 0.0;
	int32 NextHitIndex = 0;
	bool bWaitingForImpact = false;
	bool bSwingAnimationStarted = false;
	bool bRecoveringSwing = false;
	bool bRestoreControllerRotation = false;
};
