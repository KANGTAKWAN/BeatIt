#include "GAS/Abilities/BIBossAttackAbility.h"

#include "Boss/BIBossAIController.h"
#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/BIAttributeSet.h"
#include "GAS/BIGameplayTags.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBossAttack, Log, All);

namespace
{
	constexpr double MaxHitLatenessBeats = 0.25;
}

UBIBossAttackAbility::UBIBossAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	SetAssetTags(FGameplayTagContainer(BITags::Ability_Attack));
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Attack);

	static ConstructorHelpers::FObjectFinderOptional<UBIBossAttackPattern> DefaultPattern(
		TEXT("/Game/BeatIt/Patterns/DA_BIBossRollingCharge.DA_BIBossRollingCharge"));
	AttackPattern = DefaultPattern.Get();

	static ConstructorHelpers::FObjectFinderOptional<UBIBossAttackPattern> AlternatePattern(
		TEXT("/Game/BeatIt/Patterns/DA_BIBossDoubleSwing.DA_BIBossDoubleSwing"));
	AlternateAttackPattern = AlternatePattern.Get();

	static ConstructorHelpers::FObjectFinderOptional<UBIBossAttackPattern> GroundSmashPattern(
		TEXT("/Game/BeatIt/Patterns/DA_BIBossGroundSmash.DA_BIBossGroundSmash"));
	GroundSmashAttackPattern = GroundSmashPattern.Get();
}

void UBIBossAttackAbility::PrepareAttackPattern()
{
	if (IsActive() || RequestedAttackPattern)
	{
		return;
	}

	if (!bUseRandomAttackPattern)
	{
		RequestedAttackPattern = AttackPattern;
		return;
	}

	TArray<UBIBossAttackPattern*, TInlineAllocator<3>> AvailablePatterns;
	for (UBIBossAttackPattern* Pattern : {AttackPattern.Get(), AlternateAttackPattern.Get(), GroundSmashAttackPattern.Get()})
	{
		if (Pattern && !Pattern->Hits.IsEmpty() && Pattern->DamageEffect)
		{
			AvailablePatterns.AddUnique(Pattern);
		}
	}
	if (!AvailablePatterns.IsEmpty())
	{
		RequestedAttackPattern = AvailablePatterns[FMath::RandHelper(AvailablePatterns.Num())];
	}
}

bool UBIBossAttackAbility::TryActivatePreparedAttackPattern(UAbilitySystemComponent& ASC, FGameplayAbilitySpecHandle Handle)
{
	if (IsActive())
	{
		return false;
	}

	PrepareAttackPattern();
	const bool bActivated = ASC.TryActivateAbility(Handle);
	RequestedAttackPattern = nullptr;
	return bActivated;
}

bool UBIBossAttackAbility::IsInExtendedAttackRange(float DistanceToTarget) const
{
	const UBIBossAttackPattern* Pattern = RequestedAttackPattern ? RequestedAttackPattern.Get() : AttackPattern.Get();
	return Pattern && Pattern->AttackStartRange > 0.f && DistanceToTarget <= Pattern->AttackStartRange;
}

void UBIBossAttackAbility::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);

	ABIBossCharacter* NewBoss = Cast<ABIBossCharacter>(ActorInfo->AvatarActor.Get());
	if (IsActive() && BossCharacter.Get() != NewBoss)
	{
		CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
	}
	BossCharacter = NewBoss;
}

bool UBIBossAttackAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UBIBossAttackPattern* Pattern = RequestedAttackPattern ? RequestedAttackPattern.Get() : AttackPattern.Get();
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		|| !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AvatarActor->IsA<ABIBossCharacter>()
		|| !Pattern || Pattern->Hits.IsEmpty() || !Pattern->DamageEffect)
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	const UWorld* World = ASC ? ASC->GetWorld() : nullptr;
	const UBIRhythmSubsystem* Rhythm = World ? World->GetSubsystem<UBIRhythmSubsystem>() : nullptr;
	return ActorInfo->GetAnimInstance() && Rhythm && Rhythm->IsBeatClockRunning() && Rhythm->GetCurrentBeat() >= 0.0;
}

void UBIBossAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ABIBossCharacter* Boss = BossCharacter.Get();
	ABIBossAIController* Controller = Boss ? Cast<ABIBossAIController>(Boss->GetController()) : nullptr;
	UBIRhythmSubsystem* Rhythm = Boss ? Boss->GetWorld()->GetSubsystem<UBIRhythmSubsystem>() : nullptr;
	if (!Controller || !IsValid(Controller->TargetPlayer) || !Rhythm || !Rhythm->IsBeatClockRunning()
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (!IsActive())
	{
		return;
	}

	ActiveAttackPattern = RequestedAttackPattern ? RequestedAttackPattern : AttackPattern;
	UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss attack pattern: %s"), *GetNameSafe(ActiveAttackPattern.Get()));
	AttackTarget = Controller->TargetPlayer.Get();
	AttackRhythm = Rhythm;
	ClockStoppedHandle = Rhythm->OnBeatClockStopped.AddUObject(this, &UBIBossAttackAbility::HandleBeatClockStopped);
	BeatUpdateHandle = Rhythm->OnBeatUpdated.AddUObject(this, &UBIBossAttackAbility::UpdateAttackMontagePosition);
	const FBIBossPatternHit& FirstHit = ActiveAttackPattern->Hits[0];
	PatternStartBeat = FMath::FloorToDouble(Rhythm->GetCurrentBeat()) + 1.0
		+ FMath::Max(0.0, FirstHit.WindupBeats - FirstHit.BeatOffset);
	Boss->GetCharacterMovement()->StopMovementImmediately();
	ScheduleNextAttackBeat();
}

void UBIBossAttackAbility::ScheduleNextAttackBeat()
{
	double TargetBeat = PatternStartBeat + ActiveAttackPattern->Hits.Last().BeatOffset + ActiveAttackPattern->RecoveryBeats;
	if (NextHitIndex < ActiveAttackPattern->Hits.Num())
	{
		const FBIBossPatternHit& Hit = ActiveAttackPattern->Hits[NextHitIndex];
		TargetBeat = PatternStartBeat + Hit.BeatOffset - (bWaitingForImpact ? 0.0 : Hit.WindupBeats);
	}

	UBIRhythmSubsystem* Rhythm = AttackRhythm.Get();
	ScheduledBeatHandle = Rhythm
		? Rhythm->ScheduleAtBeat(FMath::Max(0.0, TargetBeat), FBIBeatCallback::CreateUObject(this, &UBIBossAttackAbility::HandleAttackBeat))
		: 0;
	if (ScheduledBeatHandle == 0)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
	}
}

void UBIBossAttackAbility::HandleBeatClockStopped()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UBIBossAttackAbility::UpdateAttackMontagePosition(double CurrentBeat)
{
	if (PassThroughDistancePastTarget > 0.f)
	{
		UpdatePassThrough(CurrentBeat);
		return;
	}

	if (bRecoveringFromHit)
	{
		const FBIBossPatternHit& PreviousHit = ActiveAttackPattern->Hits[NextHitIndex - 1];
		const UBIRhythmSubsystem* Rhythm = AttackRhythm.Get();
		ABIBossCharacter* Boss = BossCharacter.Get();
		UAnimInstance* AnimInstance = Boss ? Boss->GetMesh()->GetAnimInstance() : nullptr;
		if (Rhythm && AnimInstance && ActiveAttackMontage)
		{
			const double BeatsSinceHit = FMath::Max(0.0, CurrentBeat - (PatternStartBeat + PreviousHit.BeatOffset));
			const float RecoveryPosition = PreviousHit.ContactTime + static_cast<float>(BeatsSinceHit * Rhythm->GetSecondsPerBeat());
			AnimInstance->Montage_SetPosition(ActiveAttackMontage, FMath::Min(RecoveryPosition, ActiveAttackMontage->GetPlayLength()));
		}
		return;
	}

	if (!bWaitingForImpact || !bAttackMontageStarted || !ActiveAttackMontage)
	{
		return;
	}

	const FBIBossPatternHit& Hit = ActiveAttackPattern->Hits[NextHitIndex];
	const bool bHasFollowup = ActiveAttackPattern->Hits.IsValidIndex(NextHitIndex + 1)
		&& ActiveAttackPattern->Hits[NextHitIndex + 1].bContinuePreviousAnimation;
	if (!Hit.bContinuePreviousAnimation && !bHasFollowup)
	{
		return;
	}

	const double EndBeat = PatternStartBeat + Hit.BeatOffset;
	const double StartBeat = Hit.bContinuePreviousAnimation
		? PatternStartBeat + ActiveAttackPattern->Hits[NextHitIndex - 1].BeatOffset : EndBeat - Hit.WindupBeats;
	const float StartPosition = Hit.bContinuePreviousAnimation ? ActiveAttackPattern->Hits[NextHitIndex - 1].ContactTime : 0.f;
	const float Alpha = EndBeat > StartBeat ? static_cast<float>(FMath::Clamp((CurrentBeat - StartBeat) / (EndBeat - StartBeat), 0.0, 1.0)) : 1.f;
	if (ABIBossCharacter* Boss = BossCharacter.Get())
	{
		if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_SetPosition(ActiveAttackMontage, FMath::Lerp(StartPosition, Hit.ContactTime, Alpha));
		}
	}
}

void UBIBossAttackAbility::HandleAttackBeat(double CurrentBeat)
{
	ScheduledBeatHandle = 0;
	ABIBossCharacter* Boss = BossCharacter.Get();
	APawn* Target = AttackTarget.Get();
	const UBIRhythmSubsystem* Rhythm = AttackRhythm.Get();
	if (!Boss || !Target || !Rhythm || !Rhythm->IsBeatClockRunning())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	if (NextHitIndex == ActiveAttackPattern->Hits.Num())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}

	const FBIBossPatternHit& Hit = ActiveAttackPattern->Hits[NextHitIndex];
	const double HitBeat = PatternStartBeat + Hit.BeatOffset;
	const double BeatsUntilHit = HitBeat - CurrentBeat;
	if (bWaitingForImpact)
	{
		// 타격 처리 중 사망으로 StateTree가 종료될 수 있으므로 진행 상태부터 갱신한다.
		const int32 HitNumber = ++NextHitIndex;
		const bool bHadStartedAttackMontage = bAttackMontageStarted;
		const bool bCanHit = bHadStartedAttackMontage && BeatsUntilHit >= -MaxHitLatenessBeats;
		bWaitingForImpact = ActiveAttackPattern->Hits.IsValidIndex(NextHitIndex)
			&& ActiveAttackPattern->Hits[NextHitIndex].bContinuePreviousAnimation;
		bAttackMontageStarted = bAttackMontageStarted && bWaitingForImpact;
		if (bHadStartedAttackMontage && Hit.bContinuePreviousAnimation && !bWaitingForImpact)
		{
			bRecoveringFromHit = ActiveAttackPattern->Hits.IsValidIndex(NextHitIndex);
			if (!bRecoveringFromHit)
			{
				if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
				{
					AnimInstance->Montage_SetPlayRate(ActiveAttackMontage, 1.f);
				}
			}
		}
		if (bCanHit)
		{
			UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss hit %d at beat %.3f (target %.3f)"),
				HitNumber, CurrentBeat, HitBeat);
			if (const UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance(); AnimInstance && ActiveAttackMontage)
			{
				UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss contact pose %d at %.3fs (target %.3fs)"),
					HitNumber, AnimInstance->Montage_GetPosition(ActiveAttackMontage), Hit.ContactTime);
			}
			ApplyAttackHit(*Boss, Hit, *Target, HitBeat);
		}
	}
	else if (BeatsUntilHit > 0.0)
	{
		bWaitingForImpact = true;
		if (Hit.Sequence)
		{
			StartAttackWindup(*Boss, Hit, *Target, BeatsUntilHit * Rhythm->GetSecondsPerBeat());
			UpdateAttackMontagePosition(CurrentBeat);
		}
	}
	else
	{
		// 프레임 지연으로 예고 시점과 타격 시점이 함께 지났으면 해당 타격을 건너뛴다.
		bRecoveringFromHit = false;
		++NextHitIndex;
	}

	if (IsActive())
	{
		ScheduleNextAttackBeat();
	}
}

void UBIBossAttackAbility::StartAttackWindup(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target, double SecondsUntilHit)
{
	UAnimInstance* AnimInstance = Boss.GetMesh()->GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}

	const float ContactTime = FMath::Clamp(Hit.ContactTime, 0.01f, Hit.Sequence->GetPlayLength());
	// 평소에는 박에 맞게 속도를 조절하고, 프레임이 조금 늦었으면 재생 위치도 앞당긴다.
	const float PlayRate = FMath::Min(2.5f, static_cast<float>(ContactTime / SecondsUntilHit));
	const float StartTime = FMath::Max(0.f, ContactTime - PlayRate * static_cast<float>(SecondsUntilHit));
	FMontageBlendSettings BlendIn;
	BlendIn.Blend.BlendTime = 0.06f;
	if (bRecoveringFromHit && ActiveAttackMontage && AnimInstance->Montage_IsActive(ActiveAttackMontage))
	{
		AnimInstance->Montage_SetPlayRate(ActiveAttackMontage, 1.f);
		BlendIn.Blend.BlendTime = FMath::Min(0.30f, static_cast<float>(SecondsUntilHit) * 0.8f);
		BlendIn.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
	}
	bRecoveringFromHit = false;
	FMontageBlendSettings BlendOut;
	BlendOut.Blend.BlendTime = 0.12f;
	ActiveAttackMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage_WithBlendSettings(
		Hit.Sequence, TEXT("DefaultSlot"), BlendIn, BlendOut, PlayRate, 1, -1.f, StartTime);
	bAttackMontageStarted = ActiveAttackMontage != nullptr;

	if (!bAttackMontageStarted)
	{
		return;
	}

	if (Hit.PassThroughDistance > 0.f || (ActiveAttackPattern->Hits.IsValidIndex(NextHitIndex + 1)
		&& ActiveAttackPattern->Hits[NextHitIndex + 1].bContinuePreviousAnimation))
	{
		// 이어치기와 통과 동작의 몽타주 위치를 오디오 박으로 진행한다.
		AnimInstance->Montage_SetPlayRate(ActiveAttackMontage, 0.f);
	}

	LockAttackFacing(Boss, Target);
	TryStartWindupJump(Boss, Hit, SecondsUntilHit);
	if (Hit.PassThroughDistance > 0.f)
	{
		StartPassThrough(Boss, Target, Hit, SecondsUntilHit);
	}
}

void UBIBossAttackAbility::LockAttackFacing(ABIBossCharacter& Boss, const APawn& Target)
{
	// 예고 방향을 타격까지 고정해서 옆으로 피할 수 있게 한다.
	UCharacterMovementComponent* Movement = Boss.GetCharacterMovement();
	bRestoreControllerRotation |= Movement->bUseControllerDesiredRotation;
	Movement->bUseControllerDesiredRotation = false;
	FVector ToTarget = Target.GetActorLocation() - Boss.GetActorLocation();
	ToTarget.Z = 0.0;
	if (!ToTarget.IsNearlyZero())
	{
		Boss.SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
	}
}

void UBIBossAttackAbility::TryStartWindupJump(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, double SecondsUntilHit) const
{
	const UCharacterMovementComponent* Movement = Boss.GetCharacterMovement();
	if (Hit.bJumpOnWindup && Movement->IsMovingOnGround() && Movement->GetGravityZ() < 0.f)
	{
		// 같은 높이로 돌아오는 데 남은 예고 시간만큼 걸리도록 이륙 속도를 정한다.
		const float JumpSpeed = static_cast<float>(-Movement->GetGravityZ() * SecondsUntilHit * 0.5);
		Boss.LaunchCharacter(FVector(0.f, 0.f, JumpSpeed), true, true);
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss jump windup for hit %d"), NextHitIndex + 1);
	}
}

void UBIBossAttackAbility::StartPassThrough(ABIBossCharacter& Boss, APawn& Target, const FBIBossPatternHit& Hit, double SecondsUntilHit)
{
	StopPassThrough();
	PassThroughOrigin = Boss.GetActorLocation();
	PassThroughDirection = Boss.GetActorForwardVector().GetSafeNormal2D();
	PassThroughHitBeat = PatternStartBeat + Hit.BeatOffset;
	PassThroughStartBeat = PassThroughHitBeat - SecondsUntilHit / AttackRhythm->GetSecondsPerBeat();
	PassThroughEndBeat = PassThroughHitBeat + FMath::Max(0.01, Hit.PassThroughBeats);
	PassThroughDistanceToTarget = FVector::Dist2D(PassThroughOrigin, Target.GetActorLocation());
	const float CollisionClearance = Boss.GetSimpleCollisionRadius() + Target.GetSimpleCollisionRadius() + 20.f;
	PassThroughDistancePastTarget = FMath::Max(Hit.PassThroughDistance, CollisionClearance);
	const float MontageLength = ActiveAttackMontage->GetPlayLength();
	PassThroughContactTime = FMath::Clamp(Hit.ContactTime, 0.f, MontageLength);
	PassThroughEndTime = Hit.PassThroughEndTime > 0.f
		? FMath::Clamp(Hit.PassThroughEndTime, PassThroughContactTime, MontageLength)
		: MontageLength;
	UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss pass-through started %.1f cm from target"), PassThroughDistanceToTarget);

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

void UBIBossAttackAbility::UpdatePassThrough(double CurrentBeat)
{
	ABIBossCharacter* Boss = BossCharacter.Get();
	if (!Boss || !AttackTarget.IsValid())
	{
		StopPassThrough();
		return;
	}

	const float ApproachAlpha = static_cast<float>(FMath::Clamp(
		(CurrentBeat - PassThroughStartBeat) / (PassThroughHitBeat - PassThroughStartBeat), 0.0, 1.0));
	const float ExitAlpha = static_cast<float>(FMath::Clamp(
		(CurrentBeat - PassThroughHitBeat) / (PassThroughEndBeat - PassThroughHitBeat), 0.0, 1.0));
	const double Distance = PassThroughDistanceToTarget * ApproachAlpha + PassThroughDistancePastTarget * ExitAlpha;
	const float MontagePosition = PassThroughContactTime * ApproachAlpha
		+ (PassThroughEndTime - PassThroughContactTime) * ExitAlpha;
	if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance(); AnimInstance && ActiveAttackMontage)
	{
		AnimInstance->Montage_SetPosition(ActiveAttackMontage, MontagePosition);
	}

	FVector Destination = PassThroughOrigin + PassThroughDirection * Distance;
	Destination.Z = Boss->GetActorLocation().Z;

	FHitResult Block;
	Boss->SetActorLocation(Destination, true, &Block);
	if (!IsActive())
	{
		return;
	}
	if (Block.bBlockingHit || CurrentBeat >= PassThroughEndBeat)
	{
		const double Travel = FVector::DotProduct(Boss->GetActorLocation() - PassThroughOrigin, PassThroughDirection);
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss pass-through ended %.1f cm past initial target position at montage %.3fs (blocked: %d)"),
			Travel - PassThroughDistanceToTarget, MontagePosition, Block.bBlockingHit);
		StopPassThrough();
	}
}

void UBIBossAttackAbility::StopPassThrough()
{
	ABIBossCharacter* Boss = BossCharacter.Get();
	APawn* Target = AttackTarget.Get();
	if (Boss && PassThroughDistancePastTarget > 0.f && ActiveAttackMontage)
	{
		if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_SetPlayRate(ActiveAttackMontage, 1.f);
		}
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

	bIgnoreTargetDuringPassThrough = false;
	bIgnoreBossDuringPassThrough = false;
	PassThroughDistancePastTarget = 0.f;
}

bool UBIBossAttackAbility::IsTargetInHitRange(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, const APawn& Target) const
{
	const FQuat Rotation = Boss.GetActorQuat();
	const FVector Center = Boss.GetActorLocation() + Rotation.GetForwardVector() * Hit.ForwardOffset;
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeBox(Hit.BoxExtent), FCollisionQueryParams(SCENE_QUERY_STAT(BIBossHitRange), false, &Boss));

	return Overlaps.ContainsByPredicate([&Target](const FOverlapResult& Overlap) { return Overlap.GetActor() == &Target; });
}

void UBIBossAttackAbility::ApplyAttackHit(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target, double HitBeat) const
{
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Target);
	if (!SourceASC || !TargetASC)
	{
		return;
	}

	if (!IsTargetInHitRange(Boss, Hit, Target))
	{
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss attack missed %s: local offset %s"),
			*Target.GetName(), *Boss.GetActorQuat().UnrotateVector(Target.GetActorLocation() - Boss.GetActorLocation()).ToCompactString());
		return;
	}

	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(ActiveAttackPattern->DamageEffect, GetAbilityLevel());
	if (Spec.IsValid())
	{
		const FGameplayAttribute Health = UBIAttributeSet::GetHealthAttribute();
		const float HealthBeforeHit = TargetASC->GetNumericAttribute(Health);
		Spec.Data->SetSetByCallerMagnitude(BITags::Data_Damage, -Hit.Damage);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
		const float HealthAfterHit = TargetASC->GetNumericAttribute(Health);
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss attack hit %s: health %.1f -> %.1f"),
			*Target.GetName(), HealthBeforeHit, HealthAfterHit);
		if (HealthAfterHit > 0.f && HealthAfterHit < HealthBeforeHit)
		{
			ScheduleDamageOverTime(Hit, HitBeat, *TargetASC, *Spec.Data);
		}
	}
}

void UBIBossAttackAbility::ScheduleDamageOverTime(const FBIBossPatternHit& Hit, double HitBeat,
	UAbilitySystemComponent& TargetASC, const FGameplayEffectSpec& HitSpec) const
{
	UBIRhythmSubsystem* Rhythm = AttackRhythm.Get();
	if (!Rhythm || Hit.DamagePerBeat <= 0.f || Hit.DamageOverTimeBeats <= 0)
	{
		return;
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
			[WeakSource, WeakTarget, DamageSpec, TickNumber](double CurrentBeat)
			{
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

void UBIBossAttackAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (!IsEndAbilityValid(Handle, ActorInfo))
	{
		return;
	}

	if (UBIRhythmSubsystem* Rhythm = AttackRhythm.Get())
	{
		Rhythm->OnBeatClockStopped.Remove(ClockStoppedHandle);
		Rhythm->OnBeatUpdated.Remove(BeatUpdateHandle);
		Rhythm->CancelScheduledBeat(ScheduledBeatHandle);
	}
	AttackRhythm.Reset();
	ClockStoppedHandle.Reset();
	BeatUpdateHandle.Reset();
	ScheduledBeatHandle = 0;
	StopPassThrough();
	AttackTarget.Reset();
	ActiveAttackPattern = nullptr;
	NextHitIndex = 0;
	bWaitingForImpact = false;
	bAttackMontageStarted = false;
	bRecoveringFromHit = false;

	if (ABIBossCharacter* Boss = BossCharacter.Get())
	{
		if (ActiveAttackMontage)
		{
			if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
			{
				AnimInstance->Montage_Stop(0.12f, ActiveAttackMontage);
			}
		}

		if (bRestoreControllerRotation)
		{
			Boss->GetCharacterMovement()->bUseControllerDesiredRotation = true;
		}
	}
	ActiveAttackMontage = nullptr;
	bRestoreControllerRotation = false;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
