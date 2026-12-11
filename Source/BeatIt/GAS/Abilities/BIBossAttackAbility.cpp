#include "GAS/Abilities/BIBossAttackAbility.h"

#include "Boss/BIBossAIController.h"
#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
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
		TEXT("/Game/BeatIt/Patterns/DA_BIBossGroundSmash.DA_BIBossGroundSmash"));
	AttackPattern = DefaultPattern.Get();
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
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		|| !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AvatarActor->IsA<ABIBossCharacter>()
		|| !AttackPattern || AttackPattern->Hits.IsEmpty() || !AttackPattern->DamageEffect)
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

	AttackTarget = Controller->TargetPlayer.Get();
	AttackRhythm = Rhythm;
	ClockStoppedHandle = Rhythm->OnBeatClockStopped.AddUObject(this, &UBIBossAttackAbility::HandleBeatClockStopped);
	BeatUpdateHandle = Rhythm->OnBeatUpdated.AddUObject(this, &UBIBossAttackAbility::UpdateSwingPose);
	const FBIBossPatternHit& FirstHit = AttackPattern->Hits[0];
	PatternStartBeat = FMath::FloorToDouble(Rhythm->GetCurrentBeat()) + 1.0
		+ FMath::Max(0.0, FirstHit.WindupBeats - FirstHit.BeatOffset);
	Boss->GetCharacterMovement()->StopMovementImmediately();
	ScheduleNextAttackBeat();
}

void UBIBossAttackAbility::ScheduleNextAttackBeat()
{
	double TargetBeat = PatternStartBeat + AttackPattern->Hits.Last().BeatOffset + AttackPattern->RecoveryBeats;
	if (NextHitIndex < AttackPattern->Hits.Num())
	{
		const FBIBossPatternHit& Hit = AttackPattern->Hits[NextHitIndex];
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

void UBIBossAttackAbility::UpdateSwingPose(double CurrentBeat)
{
	if (bRecoveringSwing)
	{
		const FBIBossPatternHit& PreviousHit = AttackPattern->Hits[NextHitIndex - 1];
		const UBIRhythmSubsystem* Rhythm = AttackRhythm.Get();
		ABIBossCharacter* Boss = BossCharacter.Get();
		UAnimInstance* AnimInstance = Boss ? Boss->GetMesh()->GetAnimInstance() : nullptr;
		if (Rhythm && AnimInstance && ActiveSwingMontage)
		{
			const double BeatsSinceHit = FMath::Max(0.0, CurrentBeat - (PatternStartBeat + PreviousHit.BeatOffset));
			const float RecoveryPosition = PreviousHit.ContactTime + static_cast<float>(BeatsSinceHit * Rhythm->GetSecondsPerBeat());
			AnimInstance->Montage_SetPosition(ActiveSwingMontage, FMath::Min(RecoveryPosition, ActiveSwingMontage->GetPlayLength()));
		}
		return;
	}

	if (!bWaitingForImpact || !bSwingAnimationStarted || !ActiveSwingMontage)
	{
		return;
	}

	const FBIBossPatternHit& Hit = AttackPattern->Hits[NextHitIndex];
	const bool bHasFollowup = AttackPattern->Hits.IsValidIndex(NextHitIndex + 1)
		&& AttackPattern->Hits[NextHitIndex + 1].bContinuePreviousAnimation;
	if (!Hit.bContinuePreviousAnimation && !bHasFollowup)
	{
		return;
	}

	const double EndBeat = PatternStartBeat + Hit.BeatOffset;
	const double StartBeat = Hit.bContinuePreviousAnimation
		? PatternStartBeat + AttackPattern->Hits[NextHitIndex - 1].BeatOffset : EndBeat - Hit.WindupBeats;
	const float StartPosition = Hit.bContinuePreviousAnimation ? AttackPattern->Hits[NextHitIndex - 1].ContactTime : 0.f;
	const float Alpha = EndBeat > StartBeat ? static_cast<float>(FMath::Clamp((CurrentBeat - StartBeat) / (EndBeat - StartBeat), 0.0, 1.0)) : 1.f;
	if (ABIBossCharacter* Boss = BossCharacter.Get())
	{
		if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_SetPosition(ActiveSwingMontage, FMath::Lerp(StartPosition, Hit.ContactTime, Alpha));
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

	if (NextHitIndex == AttackPattern->Hits.Num())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}

	const FBIBossPatternHit& Hit = AttackPattern->Hits[NextHitIndex];
	const double HitBeat = PatternStartBeat + Hit.BeatOffset;
	const double BeatsUntilHit = HitBeat - CurrentBeat;
	if (bWaitingForImpact)
	{
		// 타격 처리 중 사망으로 StateTree가 종료될 수 있으므로 진행 상태부터 갱신한다.
		const int32 SwingNumber = ++NextHitIndex;
		const bool bPlayedSwing = bSwingAnimationStarted;
		const bool bCanHit = bPlayedSwing && BeatsUntilHit >= -MaxHitLatenessBeats;
		bWaitingForImpact = AttackPattern->Hits.IsValidIndex(NextHitIndex)
			&& AttackPattern->Hits[NextHitIndex].bContinuePreviousAnimation;
		bSwingAnimationStarted = bSwingAnimationStarted && bWaitingForImpact;
		if (bPlayedSwing && Hit.bContinuePreviousAnimation && !bWaitingForImpact)
		{
			bRecoveringSwing = AttackPattern->Hits.IsValidIndex(NextHitIndex);
			if (!bRecoveringSwing)
			{
				if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
				{
					AnimInstance->Montage_SetPlayRate(ActiveSwingMontage, 1.f);
				}
			}
		}
		if (bCanHit)
		{
			UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss hit %d at beat %.3f (target %.3f)"),
				SwingNumber, CurrentBeat, HitBeat);
			if (const UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance(); AnimInstance && ActiveSwingMontage)
			{
				UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss contact pose %d at %.3fs (target %.3fs)"),
					SwingNumber, AnimInstance->Montage_GetPosition(ActiveSwingMontage), Hit.ContactTime);
			}
			ApplySwingHit(*Boss, Hit, *Target);
		}
	}
	else if (BeatsUntilHit > 0.0)
	{
		bWaitingForImpact = true;
		if (Hit.Sequence)
		{
			PlaySwing(*Boss, Hit, *Target, BeatsUntilHit * Rhythm->GetSecondsPerBeat());
			UpdateSwingPose(CurrentBeat);
		}
	}
	else
	{
		// 프레임 지연으로 예고 시점과 타격 시점이 함께 지났으면 해당 타격을 건너뛴다.
		bRecoveringSwing = false;
		++NextHitIndex;
	}

	if (IsActive())
	{
		ScheduleNextAttackBeat();
	}
}

void UBIBossAttackAbility::PlaySwing(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target, double SecondsUntilHit)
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
	if (bRecoveringSwing && ActiveSwingMontage && AnimInstance->Montage_IsActive(ActiveSwingMontage))
	{
		AnimInstance->Montage_SetPlayRate(ActiveSwingMontage, 1.f);
		BlendIn.Blend.BlendTime = FMath::Min(0.30f, static_cast<float>(SecondsUntilHit) * 0.8f);
		BlendIn.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
	}
	bRecoveringSwing = false;
	FMontageBlendSettings BlendOut;
	BlendOut.Blend.BlendTime = 0.12f;
	ActiveSwingMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage_WithBlendSettings(
		Hit.Sequence, TEXT("DefaultSlot"), BlendIn, BlendOut, PlayRate, 1, -1.f, StartTime);
	bSwingAnimationStarted = ActiveSwingMontage != nullptr;

	if (bSwingAnimationStarted)
	{
		if (AttackPattern->Hits.IsValidIndex(NextHitIndex + 1)
			&& AttackPattern->Hits[NextHitIndex + 1].bContinuePreviousAnimation)
		{
			// 손이 닿는 프레임까지 몽타주 위치를 오디오 박으로 진행한다.
			AnimInstance->Montage_SetPlayRate(ActiveSwingMontage, 0.f);
		}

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

		if (Hit.bJumpOnWindup && Movement->IsMovingOnGround() && Movement->GetGravityZ() < 0.f)
		{
			// 같은 높이로 돌아오는 데 남은 예고 시간만큼 걸리도록 이륙 속도를 정한다.
			const float JumpSpeed = static_cast<float>(-Movement->GetGravityZ() * SecondsUntilHit * 0.5);
			Boss.LaunchCharacter(FVector(0.f, 0.f, JumpSpeed), true, true);
			UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss jump windup for hit %d"), NextHitIndex + 1);
		}
	}
}

bool UBIBossAttackAbility::IsTargetInSwingRange(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, const APawn& Target) const
{
	const FQuat Rotation = Boss.GetActorQuat();
	const FVector Center = Boss.GetActorLocation() + Rotation.GetForwardVector() * Hit.ForwardOffset;
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeBox(Hit.BoxExtent), FCollisionQueryParams(SCENE_QUERY_STAT(BIBossSwing), false, &Boss));

	return Overlaps.ContainsByPredicate([&Target](const FOverlapResult& Overlap) { return Overlap.GetActor() == &Target; });
}

void UBIBossAttackAbility::ApplySwingHit(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, APawn& Target) const
{
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Target);
	if (!SourceASC || !TargetASC)
	{
		return;
	}

	if (!IsTargetInSwingRange(Boss, Hit, Target))
	{
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss swing missed %s: local offset %s"),
			*Target.GetName(), *Boss.GetActorQuat().UnrotateVector(Target.GetActorLocation() - Boss.GetActorLocation()).ToCompactString());
		return;
	}

	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(AttackPattern->DamageEffect, GetAbilityLevel());
	if (Spec.IsValid())
	{
		const FGameplayAttribute Health = UBIAttributeSet::GetHealthAttribute();
		const float HealthBeforeHit = TargetASC->GetNumericAttribute(Health);
		Spec.Data->SetSetByCallerMagnitude(BITags::Data_Damage, -Hit.Damage);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss swing hit %s: health %.1f -> %.1f"),
			*Target.GetName(), HealthBeforeHit, TargetASC->GetNumericAttribute(Health));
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
	AttackTarget.Reset();
	NextHitIndex = 0;
	bWaitingForImpact = false;
	bSwingAnimationStarted = false;
	bRecoveringSwing = false;

	if (ABIBossCharacter* Boss = BossCharacter.Get())
	{
		if (ActiveSwingMontage)
		{
			if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
			{
				AnimInstance->Montage_Stop(0.12f, ActiveSwingMontage);
			}
		}

		if (bRestoreControllerRotation)
		{
			Boss->GetCharacterMovement()->bUseControllerDesiredRotation = true;
		}
	}
	ActiveSwingMontage = nullptr;
	bRestoreControllerRotation = false;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
