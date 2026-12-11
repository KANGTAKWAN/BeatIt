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
	void PrepareAttackPattern();
	bool TryActivatePreparedAttackPattern(UAbilitySystemComponent& ASC, FGameplayAbilitySpecHandle Handle);
	bool IsInExtendedAttackRange(float DistanceToTarget) const;
	static constexpr float MeleeAcceptanceRadius = 35.f;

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
	void UpdateAttackMontagePosition(double CurrentBeat);
	void StartAttackWindup(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target, double SecondsUntilHit);
	void LockAttackFacing(ABIBossCharacter& Boss, const APawn& Target);
	void TryStartWindupJump(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, double SecondsUntilHit) const;
	void StartPassThrough(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit, double SecondsUntilHit);
	void UpdatePassThrough(double CurrentBeat);
	void StopPassThrough();
	bool IsTargetInHitRange(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, const APawn& Target) const;
	void ApplyAttackHit(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target, double HitBeat) const;
	void ScheduleDamageOverTime(const FBIBossPatternHit& Hit, double HitBeat, UAbilitySystemComponent& TargetASC,
		const FGameplayEffectSpec& HitSpec) const;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TObjectPtr<UBIBossAttackPattern> AttackPattern;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TObjectPtr<UBIBossAttackPattern> AlternateAttackPattern;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TObjectPtr<UBIBossAttackPattern> GroundSmashAttackPattern;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	bool bUseRandomAttackPattern = true;

	UPROPERTY(Transient)
	TObjectPtr<UBIBossAttackPattern> RequestedAttackPattern;

	UPROPERTY(Transient)
	TObjectPtr<UBIBossAttackPattern> ActiveAttackPattern;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveAttackMontage;

	TWeakObjectPtr<ABIBossCharacter> BossCharacter;
	TWeakObjectPtr<APawn> AttackTarget;
	TWeakObjectPtr<UBIRhythmSubsystem> AttackRhythm;
	FDelegateHandle ClockStoppedHandle;
	FDelegateHandle BeatUpdateHandle;
	uint64 ScheduledBeatHandle = 0;
	double PatternStartBeat = 0.0;
	int32 NextHitIndex = 0;
	bool bWaitingForImpact = false;
	bool bAttackMontageStarted = false;
	bool bRecoveringFromHit = false;
	bool bRestoreControllerRotation = false;

	FVector PassThroughOrigin = FVector::ZeroVector;
	FVector PassThroughDirection = FVector::ZeroVector;
	double PassThroughStartBeat = 0.0;
	double PassThroughHitBeat = 0.0;
	double PassThroughEndBeat = 0.0;
	float PassThroughDistanceToTarget = 0.f;
	float PassThroughDistancePastTarget = 0.f;
	float PassThroughContactTime = 0.f;
	float PassThroughEndTime = 0.f;
	bool bIgnoreTargetDuringPassThrough = false;
	bool bIgnoreBossDuringPassThrough = false;
};
