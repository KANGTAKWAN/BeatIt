#include "GAS/Abilities/BIBossAttackAbility.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GAS/BIAttributeSet.h"
#include "GAS/BIGameplayTags.h"
#include "HAL/PlatformTime.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIRollingCharge, Log, All);

namespace
{
	bool DoPawnsOverlapAt(const APawn& Boss, const FVector& BossLocation, const APawn& Target)
	{
		float BossRadius, BossHalfHeight, TargetRadius, TargetHalfHeight;
		Boss.GetSimpleCollisionCylinder(BossRadius, BossHalfHeight);
		Target.GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
		const FVector Offset = BossLocation - Target.GetActorLocation();
		return FMath::Abs(Offset.Z) < BossHalfHeight + TargetHalfHeight
			&& Offset.SizeSquared2D() < FMath::Square(BossRadius + TargetRadius);
	}
}

UBIBossRollingChargeAbility::UBIBossRollingChargeAbility()
{
	static ConstructorHelpers::FObjectFinderOptional<UBIBossAttackPattern> Pattern(
		TEXT("/Game/BeatIt/Patterns/DA_BIBossRollingCharge.DA_BIBossRollingCharge"));
	AttackPattern = Pattern.Get();
}

void UBIBossRollingChargeAbility::OnWindupStarted(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
	UAnimMontage& Montage, double CurrentBeat, double HitBeat)
{
	if (Hit.PassThroughDistance > 0.f)
	{
		StartPassThrough(Boss, Target, Hit, Montage, CurrentBeat, HitBeat);
		VisualBeat = -1.0;
		if (UBIRhythmSubsystem* Rhythm = GetAttackRhythm(); Rhythm && !BeatUpdateHandle.IsValid())
		{
			BeatUpdateHandle = Rhythm->OnBeatUpdated.AddUObject(this, &UBIBossRollingChargeAbility::HandleBeatUpdated);
		}
	}
}

bool UBIBossRollingChargeAbility::HandleSpecialImpact(double CurrentBeat, double SecondsPerBeat)
{
	if (!IsPassThroughActive())
	{
		return false;
	}

	PlayExit(CurrentBeat, SecondsPerBeat);
	return true;
}

void UBIBossRollingChargeAbility::HandleBeatUpdated(double CurrentBeat)
{
	if (!IsPassThroughActive())
	{
		VisualBeat = -1.0;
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

	UpdatePassThrough(VisualBeat);
}

void UBIBossRollingChargeAbility::CleanupSpecialAttack()
{
	if (UBIRhythmSubsystem* Rhythm = GetAttackRhythm())
	{
		Rhythm->OnBeatUpdated.Remove(BeatUpdateHandle);
	}
	StopPassThrough();
	BeatUpdateHandle.Reset();
}

void UBIBossRollingChargeAbility::StartPassThrough(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
	UAnimMontage& Montage, double StartBeat, double HitBeat)
{
	StopPassThrough(false);
	ChargeMontage = &Montage;
	RollFire = Boss.ShowRollFire();
	PassThroughOrigin = Boss.GetActorLocation();
	LastClearLocation = PassThroughOrigin;
	PassThroughDirection = Boss.GetActorForwardVector().GetSafeNormal2D();
	PassThroughHitBeat = HitBeat;
	PassThroughStartBeat = StartBeat;
	PassThroughEndBeat = PassThroughHitBeat + FMath::Max(0.01, Hit.PassThroughBeats);
	PassThroughDistanceToTarget = FVector::Dist2D(PassThroughOrigin, Target.GetActorLocation());
	const float CollisionClearance = Boss.GetSimpleCollisionRadius() + Target.GetSimpleCollisionRadius() + 20.f;
	PassThroughDistancePastTarget = FMath::Max(Hit.PassThroughDistance, CollisionClearance);
	const float MontageLength = Montage.GetPlayLength();
	PassThroughEndTime = Hit.PassThroughEndTime > 0.f
		? FMath::Clamp(Hit.PassThroughEndTime, FMath::Clamp(Hit.ContactTime, 0.f, MontageLength), MontageLength)
		: MontageLength;
	UE_LOG(LogBIRollingCharge, Log, TEXT("Boss pass-through started %.1f cm from target"), PassThroughDistanceToTarget);

	if (UPrimitiveComponent* BossRoot = Cast<UPrimitiveComponent>(Boss.GetRootComponent()))
	{
		bIgnoreTargetDuringPassThrough = !BossRoot->GetMoveIgnoreActors().Contains(&Target);
		if (bIgnoreTargetDuringPassThrough)
		{
			BossRoot->IgnoreActorWhenMoving(&Target, true);
		}
	}
	if (UPrimitiveComponent* TargetRoot = Cast<UPrimitiveComponent>(Target.GetRootComponent()))
	{
		bIgnoreBossDuringPassThrough = !TargetRoot->GetMoveIgnoreActors().Contains(&Boss);
		if (bIgnoreBossDuringPassThrough)
		{
			TargetRoot->IgnoreActorWhenMoving(&Boss, true);
		}
	}
}

void UBIBossRollingChargeAbility::UpdatePassThrough(double CurrentBeat)
{
	ABIBossCharacter* Boss = GetAttackBoss();
	APawn* Target = GetAttackTarget();
	if (!Boss || !Target)
	{
		StopPassThrough();
		return;
	}

	if (!DoPawnsOverlapAt(*Boss, Boss->GetActorLocation(), *Target))
	{
		LastClearLocation = Boss->GetActorLocation();
	}

	const float ApproachAlpha = static_cast<float>(FMath::Clamp(
		(CurrentBeat - PassThroughStartBeat) / (PassThroughHitBeat - PassThroughStartBeat), 0.0, 1.0));
	const float ExitAlpha = static_cast<float>(FMath::Clamp(
		(CurrentBeat - PassThroughHitBeat) / (PassThroughEndBeat - PassThroughHitBeat), 0.0, 1.0));
	const double Distance = PassThroughDistanceToTarget * ApproachAlpha + PassThroughDistancePastTarget * ExitAlpha;
	FVector Destination = PassThroughOrigin + PassThroughDirection * Distance;
	Destination.Z = Boss->GetActorLocation().Z;

	FHitResult Block;
	Boss->SetActorLocation(Destination, true, &Block);
	if (!IsPassThroughActive())
	{
		return;
	}
	if (Block.bBlockingHit || CurrentBeat >= PassThroughEndBeat)
	{
		const double Travel = FVector::DotProduct(Boss->GetActorLocation() - PassThroughOrigin, PassThroughDirection);
		UE_LOG(LogBIRollingCharge, Log, TEXT("Boss pass-through ended %.1f cm past initial target position (blocked: %d)"),
			Travel - PassThroughDistanceToTarget, Block.bBlockingHit);
		StopPassThrough();
	}
}

void UBIBossRollingChargeAbility::PlayExit(double CurrentBeat, double SecondsPerBeat)
{
	ABIBossCharacter* Boss = GetAttackBoss();
	UAnimMontage* Montage = ChargeMontage.Get();
	UAnimInstance* AnimInstance = Boss ? Boss->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || !Montage)
	{
		return;
	}

	const double SecondsUntilEnd = (PassThroughEndBeat - CurrentBeat) * SecondsPerBeat;
	const float RemainingAnimation = PassThroughEndTime - AnimInstance->Montage_GetPosition(Montage);
	if (SecondsUntilEnd > 0.0 && RemainingAnimation > 0.f)
	{
		AnimInstance->Montage_SetPlayRate(Montage, FMath::Min(2.5f, static_cast<float>(RemainingAnimation / SecondsUntilEnd)));
	}
}

void UBIBossRollingChargeAbility::StopPassThrough(bool bRestoreFacing)
{
	RollFire.Reset();

	if (!IsPassThroughActive())
	{
		return;
	}

	ABIBossCharacter* Boss = GetAttackBoss();
	APawn* Target = GetAttackTarget();
	PassThroughDistancePastTarget = 0.f;
	if (Boss && ChargeMontage.IsValid())
	{
		if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_SetPlayRate(ChargeMontage.Get(), 1.f);
		}
	}
	if (Boss && Target)
	{
		SeparateFromTarget(*Boss, *Target);
	}
	if (Boss && Target && bIgnoreTargetDuringPassThrough)
	{
		if (UPrimitiveComponent* BossRoot = Cast<UPrimitiveComponent>(Boss->GetRootComponent()))
		{
			BossRoot->IgnoreActorWhenMoving(Target, false);
		}
	}
	if (Boss && Target && bIgnoreBossDuringPassThrough)
	{
		if (UPrimitiveComponent* TargetRoot = Cast<UPrimitiveComponent>(Target->GetRootComponent()))
		{
			TargetRoot->IgnoreActorWhenMoving(Boss, false);
		}
	}

	if (Boss && bRestoreFacing)
	{
		RestoreControllerRotation(*Boss);
	}

	bIgnoreTargetDuringPassThrough = false;
	bIgnoreBossDuringPassThrough = false;
	ChargeMontage.Reset();
}

void UBIBossRollingChargeAbility::SeparateFromTarget(ABIBossCharacter& Boss, const APawn& Target) const
{
	const FVector BossLocation = Boss.GetActorLocation();
	if (!DoPawnsOverlapAt(Boss, BossLocation, Target))
	{
		return;
	}

	const FVector TargetLocation = Target.GetActorLocation();
	const FVector Forward = PassThroughDirection.IsNearlyZero()
		? Boss.GetActorForwardVector().GetSafeNormal2D() : PassThroughDirection;
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward);
	const FVector Away = (BossLocation - TargetLocation).GetSafeNormal2D();
	const double Clearance = Boss.GetSimpleCollisionRadius() + Target.GetSimpleCollisionRadius() + 2.0;
	for (const FVector& Direction : {Away, Forward, -Forward, Side, -Side})
	{
		if (Direction.IsNearlyZero())
		{
			continue;
		}

		FVector Destination = TargetLocation + Direction * Clearance;
		Destination.Z = BossLocation.Z;
		Boss.SetActorLocation(Destination, true);
		if (!DoPawnsOverlapAt(Boss, Boss.GetActorLocation(), Target))
		{
			return;
		}
	}

	// A wall can block every nearby exit. Fall back to the last clear point on the charge path.
	if (!DoPawnsOverlapAt(Boss, LastClearLocation, Target)
		&& !Boss.GetWorld()->EncroachingBlockingGeometry(&Boss, LastClearLocation, Boss.GetActorRotation()))
	{
		Boss.SetActorLocation(LastClearLocation, false, nullptr, ETeleportType::TeleportPhysics);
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
					UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss damage over time tick %d at beat %.3f: health %.1f -> %.1f"),
						TickNumber, CurrentBeat, HealthBefore, Target->GetNumericAttribute(Health));
				}
			}));
	}
}
