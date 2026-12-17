#include "GAS/Abilities/BIBossAttackAbility.h"

#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TAutoConsoleVariable<float> CVarBIBossJumpHeightMultiplier(
		TEXT("bi.Boss.JumpHeightMultiplier"),
		0.f,
		TEXT("0보다 크면 내려찍기 점프의 높이 배수를 이 값으로 바꾼다(비교 측정용). 0이면 패턴 설정을 쓴다."));
}

UBIBossSmashAbility::UBIBossSmashAbility()
{
	static ConstructorHelpers::FObjectFinderOptional<UBIBossAttackPattern> Pattern(
		TEXT("/Game/BeatIt/Patterns/DA_BIBossGroundSmash.DA_BIBossGroundSmash"));
	AttackPattern = Pattern.Get();
}

void UBIBossSmashAbility::OnWindupStarted(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit,
	UAnimMontage& Montage, double CurrentBeat, double HitBeat)
{
	UCharacterMovementComponent* Movement = Boss.GetCharacterMovement();
	const UBIRhythmSubsystem* Rhythm = GetAttackRhythm();
	if (Hit.bJumpOnWindup && Rhythm && Movement->IsMovingOnGround() && Movement->GetGravityZ() < 0.f)
	{
		const float OverrideMultiplier = CVarBIBossJumpHeightMultiplier.GetValueOnGameThread();
		const float HeightMultiplier = OverrideMultiplier > 0.f ? OverrideMultiplier : Hit.WindupJumpHeightMultiplier;
		if (HeightMultiplier > 1.f)
		{
			// Scaling gravity and launch speed together raises the apex without extending flight time.
			OriginalGravityScale = Movement->GravityScale;
			Movement->GravityScale *= HeightMultiplier;
		}
		// 착지하면 중력을 되돌리고, 착지 시각을 기록한다(배수가 1이어도 받는다).
		Boss.LandedDelegate.AddUniqueDynamic(this, &UBIBossSmashAbility::HandleWindupLanded);
		// 같은 높이로 돌아오는 데 남은 예고 시간만큼 걸리도록 이륙 속도를 정한다.
		const double SecondsUntilHit = (HitBeat - CurrentBeat) * Rhythm->GetSecondsPerBeat();
		const float JumpSpeed = static_cast<float>(-Movement->GetGravityZ() * SecondsUntilHit * 0.5);
		Boss.LaunchCharacter(FVector(0.f, 0.f, JumpSpeed), true, true);

		JumpHitBeat = HitBeat;
		JumpStartBeat = Rhythm->GetSmoothBeat();
		JumpStartZ = Boss.GetActorLocation().Z;
		JumpApexZ = JumpStartZ;
		JumpHeightMultiplier = FMath::Max(HeightMultiplier, 1.f);
		JumpLaunchSpeed = JumpSpeed;
		bJumpInFlight = true;
		if (UBIRhythmSubsystem* MutableRhythm = GetAttackRhythm(); MutableRhythm && !JumpApexHandle.IsValid())
		{
			JumpApexHandle = MutableRhythm->OnBeatUpdated.AddUObject(this, &UBIBossSmashAbility::TrackJumpApex);
		}
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss jump windup before impact at beat %.3f"), HitBeat);
	}
}

float UBIBossSmashAbility::GetFollowupPlayRate(float CurrentPosition, const FBIBossPatternHit& Hit, double SecondsUntilHit) const
{
	const float RemainingAnimation = Hit.ContactTime - CurrentPosition;
	return SecondsUntilHit > 0.0 && RemainingAnimation > 0.f
		? FMath::Min(Hit.MaxPlayRate, static_cast<float>(RemainingAnimation / SecondsUntilHit))
		: FMath::Min(Hit.MaxPlayRate, 1.f);
}

void UBIBossSmashAbility::TrackJumpApex(double CurrentBeat)
{
	if (const ABIBossCharacter* Boss = GetAttackBoss(); Boss && bJumpInFlight)
	{
		JumpApexZ = FMath::Max(JumpApexZ, static_cast<double>(Boss->GetActorLocation().Z));
	}
}

void UBIBossSmashAbility::HandleWindupLanded(const FHitResult& Hit)
{
	// 측정: 착지 시각(보정된 시계)과 타격 박의 차이, 체공 시간, 최고 높이.
	if (const UBIRhythmSubsystem* Rhythm = GetAttackRhythm(); Rhythm && bJumpInFlight)
	{
		const double LandBeat = Rhythm->GetSmoothBeat();
		const double MsPerBeat = Rhythm->GetSecondsPerBeat() * 1000.0;
		UE_LOG(LogBIBossAttack, Verbose,
			TEXT("Boss jump landed at beat %.3f (target %.3f, launched %.3f): error %.1f ms, flight %.1f ms, apex %.1f cm, multiplier %.2f, launch speed %.1f cm/s"),
			LandBeat, JumpHitBeat, JumpStartBeat, (LandBeat - JumpHitBeat) * MsPerBeat, (LandBeat - JumpStartBeat) * MsPerBeat,
			JumpApexZ - JumpStartZ, JumpHeightMultiplier, JumpLaunchSpeed);
	}
	CleanupSpecialAttack();
}

void UBIBossSmashAbility::CleanupSpecialAttack()
{
	ABIBossCharacter* Boss = GetAttackBoss();
	if (Boss)
	{
		Boss->LandedDelegate.RemoveDynamic(this, &UBIBossSmashAbility::HandleWindupLanded);
	}
	if (UBIRhythmSubsystem* Rhythm = GetAttackRhythm())
	{
		Rhythm->OnBeatUpdated.Remove(JumpApexHandle);
	}
	JumpApexHandle.Reset();
	bJumpInFlight = false;

	if (OriginalGravityScale.IsSet())
	{
		if (Boss)
		{
			Boss->GetCharacterMovement()->GravityScale = OriginalGravityScale.GetValue();
		}
		OriginalGravityScale.Reset();
	}
}
