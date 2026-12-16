#include "GAS/Abilities/BIBossAttackAbility.h"

#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UObject/ConstructorHelpers.h"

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
		if (Hit.WindupJumpHeightMultiplier > 1.f)
		{
			// Scaling gravity and launch speed together raises the apex without extending flight time.
			OriginalGravityScale = Movement->GravityScale;
			Movement->GravityScale *= Hit.WindupJumpHeightMultiplier;
			Boss.LandedDelegate.AddUniqueDynamic(this, &UBIBossSmashAbility::HandleWindupLanded);
		}
		// 같은 높이로 돌아오는 데 남은 예고 시간만큼 걸리도록 이륙 속도를 정한다.
		const double SecondsUntilHit = (HitBeat - CurrentBeat) * Rhythm->GetSecondsPerBeat();
		const float JumpSpeed = static_cast<float>(-Movement->GetGravityZ() * SecondsUntilHit * 0.5);
		Boss.LaunchCharacter(FVector(0.f, 0.f, JumpSpeed), true, true);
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

void UBIBossSmashAbility::HandleWindupLanded(const FHitResult& Hit)
{
	CleanupSpecialAttack();
}

void UBIBossSmashAbility::CleanupSpecialAttack()
{
	if (OriginalGravityScale.IsSet())
	{
		if (ABIBossCharacter* Boss = GetAttackBoss())
		{
			Boss->GetCharacterMovement()->GravityScale = OriginalGravityScale.GetValue();
			Boss->LandedDelegate.RemoveDynamic(this, &UBIBossSmashAbility::HandleWindupLanded);
		}
		OriginalGravityScale.Reset();
	}
}
