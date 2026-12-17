#include "GAS/Abilities/BIBossAttackAbility.h"

#include "AbilitySystemComponent.h"
#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"
#include "GAS/BIAttributeSet.h"
#include "GAS/BIGameplayTags.h"
#include "HAL/PlatformTime.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UObject/ConstructorHelpers.h"

UBIBossRollingChargeAbility::UBIBossRollingChargeAbility()
{
	static ConstructorHelpers::FObjectFinderOptional<UBIBossAttackPattern> Pattern(
		TEXT("/Game/BeatIt/Patterns/DA_BIBossRollingCharge.DA_BIBossRollingCharge"));
	AttackPattern = Pattern.Get();
}

void UBIBossRollingChargeAbility::OnWindupStarted(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
	UAnimMontage& Montage, double CurrentBeat, double HitBeat)
{
	ChargeOrigin = Boss.GetActorLocation();
	ChargeDirection = Boss.GetActorForwardVector().GetSafeNormal2D();
	ChargeStartBeat = CurrentBeat;
	ChargeHitBeat = HitBeat;
	ChargeDistance = FVector::Dist2D(ChargeOrigin, Target.GetActorLocation())
		- Boss.GetSimpleCollisionRadius() - Target.GetSimpleCollisionRadius();
	bCharging = ChargeDistance > 0.0;
	bContactedTarget = false;
	RollStopBeat = -1.0;
	RollStopReason = bCharging ? TEXT("none") : TEXT("no distance");
	VisualBeat = -1.0;
	RollFire = Boss.ShowRollFire();
	if (UBIRhythmSubsystem* Rhythm = GetAttackRhythm(); Rhythm && !BeatUpdateHandle.IsValid())
	{
		BeatUpdateHandle = Rhythm->OnBeatUpdated.AddUObject(this, &UBIBossRollingChargeAbility::HandleBeatUpdated);
	}
}

bool UBIBossRollingChargeAbility::ResolveMovementContact()
{
	// 측정: 타격 박 직전까지 화면에서 실제로 간 거리(마지막 확정 이동 전).
	const ABIBossCharacter* LogBoss = GetAttackBoss();
	const double TravelBeforeResolve = LogBoss
		? FVector::DotProduct(LogBoss->GetActorLocation() - ChargeOrigin, ChargeDirection) : 0.0;

	// Resolve the last step before the shared hit test, even between audio updates.
	UpdateCharge(ChargeHitBeat);

	// 측정: 타격 박에서 계획 거리와 실제 이동, 레인에서 벗어난 거리, 타깃과의 거리, 멈춘 박과 이유.
	if (const UBIRhythmSubsystem* Rhythm = GetAttackRhythm(); Rhythm && LogBoss)
	{
		const FVector Offset = LogBoss->GetActorLocation() - ChargeOrigin;
		const double Travelled = FVector::DotProduct(Offset, ChargeDirection);
		const double LaneOffset = (Offset - ChargeDirection * Travelled).Size2D();
		const APawn* Target = GetAttackTarget();
		const double TargetGap = Target ? FVector::Dist2D(LogBoss->GetActorLocation(), Target->GetActorLocation())
			- LogBoss->GetSimpleCollisionRadius() - Target->GetSimpleCollisionRadius() : -1.0;
		const double MsPerBeat = Rhythm->GetSecondsPerBeat() * 1000.0;
		UE_LOG(LogBIBossAttack, Verbose,
			TEXT("Boss roll resolved at beat %.3f (target %.3f): stopped %.1f ms from target (%s), planned %.1f cm, travelled %.1f cm (before final step %.1f cm), lane offset %.1f cm, target gap %.1f cm, contact %d"),
			Rhythm->GetSmoothBeat(), ChargeHitBeat, RollStopBeat >= 0.0 ? (RollStopBeat - ChargeHitBeat) * MsPerBeat : 0.0,
			RollStopReason, ChargeDistance, Travelled, TravelBeforeResolve, LaneOffset, TargetGap, bContactedTarget ? 1 : 0);
	}
	// Keep the visual alive independently of attack recovery and damage ticks.
	if (UBIRhythmSubsystem* Rhythm = GetAttackRhythm();
		Rhythm && RollFire && AttackPattern && AttackPattern->BossFireLingerBeats > 0.0)
	{
		Rhythm->ScheduleAtBeat(ChargeHitBeat + AttackPattern->BossFireLingerBeats,
			FBIBeatCallback::CreateLambda([Fire = RollFire](double Beat) mutable
			{
				Fire.Reset();
				UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss roll fire linger ended at beat %.3f"), Beat);
			}));
	}
	CleanupSpecialAttack();
	return bContactedTarget;
}

void UBIBossRollingChargeAbility::HandleBeatUpdated(double CurrentBeat)
{
	if (!bCharging)
	{
		return;
	}

	const UBIRhythmSubsystem* Rhythm = GetAttackRhythm();
	if (!Rhythm)
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	const double ElapsedBeats = (Now - LastVisualUpdateTime) / Rhythm->GetSecondsPerBeat();
	const double PredictedBeat = VisualBeat + ElapsedBeats;
	const double BeatError = CurrentBeat - PredictedBeat;
	LastVisualUpdateTime = Now;

	// Quartz publishes elapsed time once per audio buffer. Advance between samples
	// and correct the phase gradually so the charge moves every frame.
	if (VisualBeat < 0.0 || FMath::Abs(BeatError) > 0.5)
	{
		VisualBeat = CurrentBeat;
	}
	else
	{
		const double MaxCorrection = ElapsedBeats * 0.25;
		VisualBeat = PredictedBeat + FMath::Clamp(BeatError, -MaxCorrection, MaxCorrection);
	}

	UpdateCharge(VisualBeat);
}

void UBIBossRollingChargeAbility::CleanupSpecialAttack()
{
	if (UBIRhythmSubsystem* Rhythm = GetAttackRhythm())
	{
		Rhythm->OnBeatUpdated.Remove(BeatUpdateHandle);
	}
	bCharging = false;
	RollFire.Reset();
	BeatUpdateHandle.Reset();
}

void UBIBossRollingChargeAbility::UpdateCharge(double CurrentBeat)
{
	ABIBossCharacter* Boss = GetAttackBoss();
	const APawn* Target = GetAttackTarget();
	if (!bCharging || !Boss || !Target)
	{
		return;
	}

	// Keep the original lane so sidesteps work. Shorten it if the target approaches.
	const FVector Location = Boss->GetActorLocation();
	const double Clearance = Boss->GetSimpleCollisionRadius() + Target->GetSimpleCollisionRadius();
	const double Gap = FVector::DotProduct(Target->GetActorLocation() - Location, ChargeDirection) - Clearance;
	const double Duration = ChargeHitBeat - ChargeStartBeat;
	const double Alpha = Duration > 0.0 ? FMath::Clamp((CurrentBeat - ChargeStartBeat) / Duration, 0.0, 1.0) : 1.0;
	const double Travel = FVector::DotProduct(Location - ChargeOrigin, ChargeDirection);
	const double Step = FMath::Min(ChargeDistance * Alpha - Travel, Gap);
	FHitResult Block(ForceInit);
	if (Step > 0.0)
	{
		Boss->SetActorLocation(Location + ChargeDirection * Step, true, &Block);
	}
	if (Block.bBlockingHit || Step >= Gap || Alpha >= 1.0)
	{
		// Stopping exactly at the capsule boundary may produce no blocking hit.
		const FVector Delta = Target->GetActorLocation() - Boss->GetActorLocation();
		const double AxisLength = Boss->GetSimpleCollisionHalfHeight() + Target->GetSimpleCollisionHalfHeight() - Clearance;
		const double VerticalGap = FMath::Max(0.0, FMath::Abs(Delta.Z) - AxisLength);
		bContactedTarget = Block.bBlockingHit ? Block.GetActor() == Target
			: Delta.SizeSquared2D() + FMath::Square(VerticalGap) <= FMath::Square(Clearance + 2.0);
		bCharging = false;
		// 측정: 멈춘 시각(보정된 시계)과 이유
		const UBIRhythmSubsystem* Rhythm = GetAttackRhythm();
		RollStopBeat = Rhythm ? Rhythm->GetSmoothBeat() : CurrentBeat;
		RollStopReason = Block.bBlockingHit ? (Block.GetActor() == Target ? TEXT("blocked by target") : TEXT("blocked"))
			: Step >= Gap ? TEXT("reached target") : TEXT("full distance");
	}
}

void UBIBossRollingChargeAbility::OnDamageApplied(const FBIBossPatternHit& Hit, double HitBeat,
	UAbilitySystemComponent& TargetASC, const FGameplayEffectSpec& HitSpec) const
{
	UBIRhythmSubsystem* Rhythm = GetAttackRhythm();
	if (!Rhythm || Hit.DamagePerBeat <= 0.f || Hit.DamageOverTimeBeats <= 0)
	{
		return;
	}

	// 지속 피해 예약이 불꽃을 소유한다. 마지막 틱 실행 또는 경기 종료로 예약이
	// 모두 해제되면 보스의 구르기 종료 시점과 무관하게 불꽃도 사라진다.
	TSharedPtr<FBIRollFire> Burn;
	if (ABICharacterBase* Victim = Cast<ABICharacterBase>(TargetASC.GetAvatarActor()))
	{
		Burn = Victim->ShowRollFire();
	}

	FGameplayEffectSpec DamageSpec(HitSpec);
	DamageSpec.AddDynamicAssetTag(BITags::Effect_Damage_Unblockable);
	DamageSpec.SetSetByCallerMagnitude(BITags::Data_Damage, -Hit.DamagePerBeat);
	const TWeakObjectPtr<UAbilitySystemComponent> WeakSource(GetAbilitySystemComponentFromActorInfo());
	const TWeakObjectPtr<UAbilitySystemComponent> WeakTarget(&TargetASC);
	for (int32 Tick = 0; Tick < Hit.DamageOverTimeBeats; ++Tick)
	{
		const int32 TickNumber = Tick + 1;
		Rhythm->ScheduleAtBeat(HitBeat + TickNumber, FBIBeatCallback::CreateLambda(
			[WeakSource, WeakTarget, DamageSpec, TickNumber, Burn](double CurrentBeat)
			{
				(void)Burn; // 이 틱이 끝날 때까지 유지
				UAbilitySystemComponent* Source = WeakSource.Get();
				UAbilitySystemComponent* Target = WeakTarget.Get();
				const FGameplayAttribute Health = UBIAttributeSet::GetHealthAttribute();
				if (Source && Target && Target->GetNumericAttribute(Health) > 0.f)
				{
					const float HealthBefore = Target->GetNumericAttribute(Health);
					Source->ApplyGameplayEffectSpecToTarget(DamageSpec, Target);
					if (const ABICharacterBase* Victim = Cast<ABICharacterBase>(Target->GetAvatarActor()))
					{
						Victim->PlaySlotSound(&UBISoundSlots::BurnTick, Victim->GetActorLocation());
					}
					UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss damage over time tick %d at beat %.3f: health %.1f -> %.1f"),
						TickNumber, CurrentBeat, HealthBefore, Target->GetNumericAttribute(Health));
				}
			}));
	}
}
