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
	virtual bool ResolveMovementContact() { return false; }
	virtual float GetFollowupPlayRate(float CurrentPosition, const FBIBossPatternHit& Hit, double SecondsUntilHit) const { return 1.f; }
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
	virtual float GetFollowupPlayRate(float CurrentPosition, const FBIBossPatternHit& Hit, double SecondsUntilHit) const override;
	virtual void CleanupSpecialAttack() override;

private:
	UFUNCTION()
	void HandleWindupLanded(const FHitResult& Hit);

	/** 점프 중 매 틱 보스 높이를 기록한다(측정 로그의 최고 높이). */
	void TrackJumpApex(double CurrentBeat);

	TOptional<float> OriginalGravityScale;

	/** 착지 측정용: 이번 점프의 타격 박, 이륙 박, 이륙 높이, 최고 높이, 높이 배수, 이륙 속도 */
	FDelegateHandle JumpApexHandle;
	double JumpHitBeat = 0.0;
	double JumpStartBeat = 0.0;
	double JumpStartZ = 0.0;
	double JumpApexZ = 0.0;
	float JumpHeightMultiplier = 1.f;
	float JumpLaunchSpeed = 0.f;
	bool bJumpInFlight = false;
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
	virtual bool ResolveMovementContact() override;
	virtual void OnDamageApplied(const FBIBossPatternHit& Hit, double HitBeat, UAbilitySystemComponent& TargetASC,
		const FGameplayEffectSpec& HitSpec) const override;
	virtual void CleanupSpecialAttack() override;

private:
	void HandleBeatUpdated(double CurrentBeat);
	void UpdateCharge(double CurrentBeat);

	TSharedPtr<struct FBIRollFire> RollFire;

	FVector ChargeOrigin = FVector::ZeroVector;
	FVector ChargeDirection = FVector::ZeroVector;
	FDelegateHandle BeatUpdateHandle;
	double VisualBeat = -1.0;
	double LastVisualUpdateTime = 0.0;
	double ChargeStartBeat = 0.0;
	double ChargeHitBeat = 0.0;
	double ChargeDistance = 0.0;
	bool bCharging = false;
	bool bContactedTarget = false;

	/** 도착 측정용: 돌진이 멈춘 박(보정된 시계)과 멈춘 이유 */
	double RollStopBeat = -1.0;
	const TCHAR* RollStopReason = TEXT("none");
};
