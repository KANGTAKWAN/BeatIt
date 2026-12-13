#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Boss/BIBossAttackTimeline.h"
#include "BIBossAttackAbility.generated.h"

class ABIBossCharacter;
class UAnimMontage;
class UBIBossAttackPattern;
class UBIRhythmSubsystem;
struct FBIBossPatternHit;

DECLARE_LOG_CATEGORY_EXTERN(LogBIBossAttack, Log, All);

UCLASS(Abstract)
class BEATIT_API UBIBossAttackAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UBIBossAttackAbility();
	bool HasValidAttackPattern() const;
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
	virtual void OnWindupStarted(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
		UAnimMontage& Montage, double CurrentBeat, double HitBeat) {}
	virtual bool HandleSpecialImpact(double CurrentBeat, double SecondsPerBeat) { return false; }
	virtual float GetFollowupPlayRate(float CurrentPosition, float ContactTime, double SecondsUntilHit) const { return 1.f; }
	virtual void OnDamageApplied(const FBIBossPatternHit& Hit, double HitBeat, UAbilitySystemComponent& TargetASC,
		const FGameplayEffectSpec& HitSpec) const {}
	virtual void CleanupSpecialAttack() {}
	ABIBossCharacter* GetAttackBoss() const;
	APawn* GetAttackTarget() const;
	UBIRhythmSubsystem* GetAttackRhythm() const;
	void RestoreControllerRotation(ABIBossCharacter& Boss);

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TObjectPtr<UBIBossAttackPattern> AttackPattern;

private:
	TArray<int32> UsedLightReactions;

	void HandleAttackFinished(bool bWasCancelled);
	void ScheduleNextAttackBeat();
	void HandleAttackBeat(double CurrentBeat);
	void StartAttackWindup(ABIBossCharacter& Boss, APawn& Target, const FBIBossAttackBeat& Beat,
		double CurrentBeat, double SecondsPerBeat);
	void HandleAttackImpact(ABIBossCharacter& Boss, APawn& Target, const FBIBossAttackBeat& Beat,
		double CurrentBeat, double SecondsPerBeat);
	UAnimMontage* PlayAttackMontage(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, double SecondsUntilHit) const;
	void LockAttackFacing(ABIBossCharacter& Boss, const APawn& Target);

	UPROPERTY(Transient)
	TObjectPtr<UBIBossAttackPattern> ActiveAttackPattern;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveAttackMontage;

	TWeakObjectPtr<ABIBossCharacter> BossCharacter;
	TWeakObjectPtr<APawn> AttackTarget;
	FBIBossAttackTimeline Timeline;
	uint32 AttackExecution = 0;
	bool bAttackMontageStarted = false;
	bool bCompletedPattern = false;
	bool bRestoreControllerRotation = false;
	bool bCleaningUpAttack = false;
};

UCLASS()
class BEATIT_API UBIBossSwingAbility : public UBIBossAttackAbility
{
	GENERATED_BODY()

public:
	UBIBossSwingAbility();
};

UCLASS()
class BEATIT_API UBIBossSmashAbility : public UBIBossAttackAbility
{
	GENERATED_BODY()

public:
	UBIBossSmashAbility();

protected:
	virtual void OnWindupStarted(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
		UAnimMontage& Montage, double CurrentBeat, double HitBeat) override;
	virtual float GetFollowupPlayRate(float CurrentPosition, float ContactTime, double SecondsUntilHit) const override;
	virtual void CleanupSpecialAttack() override;

private:
	UFUNCTION()
	void HandleWindupLanded(const FHitResult& Hit);

	TOptional<float> OriginalGravityScale;
};

UCLASS()
class BEATIT_API UBIBossRollingChargeAbility : public UBIBossAttackAbility
{
	GENERATED_BODY()

public:
	UBIBossRollingChargeAbility();

protected:
	virtual void OnWindupStarted(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
		UAnimMontage& Montage, double CurrentBeat, double HitBeat) override;
	virtual bool HandleSpecialImpact(double CurrentBeat, double SecondsPerBeat) override;
	virtual void OnDamageApplied(const FBIBossPatternHit& Hit, double HitBeat, UAbilitySystemComponent& TargetASC,
		const FGameplayEffectSpec& HitSpec) const override;
	virtual void CleanupSpecialAttack() override;

private:
	bool IsPassThroughActive() const { return PassThroughDistancePastTarget > 0.f; }
	void HandleBeatUpdated(double CurrentBeat);
	void StartPassThrough(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
		UAnimMontage& Montage, double StartBeat, double HitBeat);
	void UpdatePassThrough(double CurrentBeat);
	void PlayExit(double CurrentBeat, double SecondsPerBeat);

	void StopPassThrough(bool bRestoreFacing = true);
	void SeparateFromTarget(ABIBossCharacter& Boss, const APawn& Target) const;

	TSharedPtr<struct FBIRollFire> RollFire;

	TWeakObjectPtr<UAnimMontage> ChargeMontage;
	FVector PassThroughOrigin = FVector::ZeroVector;
	FVector PassThroughDirection = FVector::ZeroVector;
	FVector LastClearLocation = FVector::ZeroVector;
	FDelegateHandle BeatUpdateHandle;
	double VisualBeat = -1.0;
	double LastVisualUpdateTime = 0.0;
	double PassThroughStartBeat = 0.0;
	double PassThroughHitBeat = 0.0;
	double PassThroughEndBeat = 0.0;
	float PassThroughDistanceToTarget = 0.f;
	float PassThroughDistancePastTarget = 0.f;
	float PassThroughEndTime = 0.f;
	bool bIgnoreTargetDuringPassThrough = false;
	bool bIgnoreBossDuringPassThrough = false;
};
