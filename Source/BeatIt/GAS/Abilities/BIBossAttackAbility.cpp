#include "GAS/Abilities/BIBossAttackAbility.h"

#include "Boss/BIBossAIController.h"
#include "Boss/BIBossAttackHit.h"
#include "Boss/BIBossAttackMontage.h"
#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Player/BIPlayerCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "GAS/BIGameplayTags.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY(LogBIBossAttack);

namespace
{
	constexpr double MaxHitLatenessBeats = 0.25;
}

UBIBossAttackAbility::UBIBossAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	SetAssetTags(FGameplayTagContainer(BITags::Ability_Attack));
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Attack);
}

UBIBossSwingAbility::UBIBossSwingAbility()
{
	static ConstructorHelpers::FObjectFinderOptional<UBIBossAttackPattern> Pattern(
		TEXT("/Game/BeatIt/Patterns/DA_BIBossDoubleSwing.DA_BIBossDoubleSwing"));
	AttackPattern = Pattern.Get();
}

bool UBIBossAttackAbility::HasValidAttackPattern() const
{
	return AttackPattern && !AttackPattern->Hits.IsEmpty() && AttackPattern->DamageEffect;
}

bool UBIBossAttackAbility::IsInExtendedAttackRange(float DistanceToTarget) const
{
	return AttackPattern && AttackPattern->AttackStartRange > 0.f && DistanceToTarget <= AttackPattern->AttackStartRange;
}

void UBIBossAttackAbility::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);

	ABIBossCharacter* NewBoss = Cast<ABIBossCharacter>(ActorInfo->AvatarActor.Get());
	if (IsActive() && BossCharacter.Get() != NewBoss)
	{
		CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
	}
}

bool UBIBossAttackAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		|| !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AvatarActor->IsA<ABIBossCharacter>()
		|| !HasValidAttackPattern())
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
	ABIBossCharacter* Boss = Cast<ABIBossCharacter>(ActorInfo->AvatarActor.Get());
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

	if (!HasValidAttackPattern())
	{
		HandleAttackFinished(true);
		return;
	}

	++AttackExecution;
	BossCharacter = Boss;
	AttackTarget = Controller->TargetPlayer;
	ActiveAttackPattern = AttackPattern;
	UsedLightReactions.Reset();
	UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss attack pattern: %s (ability: %s)"),
		*GetNameSafe(ActiveAttackPattern.Get()), *GetNameSafe(GetClass()));
	Timeline.Start(*Rhythm, *ActiveAttackPattern, FSimpleDelegate::CreateUObject(this, &UBIBossAttackAbility::HandleAttackFinished, true));
	Boss->GetCharacterMovement()->StopMovementImmediately();
	ScheduleNextAttackBeat();
}

void UBIBossAttackAbility::HandleAttackFinished(bool bWasCancelled)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bWasCancelled);
}

void UBIBossAttackAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bCleaningUpAttack || !IsEndAbilityValid(Handle, ActorInfo))
	{
		return;
	}

	if (ScopeLockCount > 0)
	{
		WaitingToExecute.Add(FPostLockDelegate::CreateUObject(this, &UBIBossAttackAbility::EndAbility,
			Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled));
		return;
	}

	{
		TGuardValue<bool> CleaningUp(bCleaningUpAttack, true);
		CleanupSpecialAttack();
		Timeline.Stop();
		if (ABIBossCharacter* Boss = GetAttackBoss())
		{
			RestoreControllerRotation(*Boss);
			if (!bCompletedPattern && ActiveAttackMontage)
			{
				if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
				{
					AnimInstance->Montage_Stop(0.12f, ActiveAttackMontage);
				}
			}
		}

		AttackTarget.Reset();
		BossCharacter.Reset();
		ActiveAttackPattern = nullptr;
		ActiveAttackMontage = nullptr;
		bAttackMontageStarted = false;
		bCompletedPattern = false;
		bRestoreControllerRotation = false;
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

ABIBossCharacter* UBIBossAttackAbility::GetAttackBoss() const
{
	return BossCharacter.Get();
}

APawn* UBIBossAttackAbility::GetAttackTarget() const
{
	return AttackTarget.Get();
}

UBIRhythmSubsystem* UBIBossAttackAbility::GetAttackRhythm() const
{
	return Timeline.GetRhythm();
}

void UBIBossAttackAbility::ScheduleNextAttackBeat()
{
	if (!Timeline.ScheduleNext(FBIBeatCallback::CreateUObject(this, &UBIBossAttackAbility::HandleAttackBeat)))
	{
		HandleAttackFinished(true);
	}
}

void UBIBossAttackAbility::HandleAttackBeat(double CurrentBeat)
{
	const uint32 Execution = AttackExecution;
	ABIBossCharacter* Boss = BossCharacter.Get();
	APawn* Target = AttackTarget.Get();
	const UBIRhythmSubsystem* Rhythm = GetAttackRhythm();
	if (!IsActive() || bCleaningUpAttack || !ActiveAttackPattern)
	{
		return;
	}
	if (!Boss || !Target || !Rhythm || !Rhythm->IsBeatClockRunning())
	{
		HandleAttackFinished(true);
		return;
	}

	const FBIBossAttackBeat Beat = Timeline.Advance(CurrentBeat);
	const double SecondsPerBeat = Rhythm->GetSecondsPerBeat();
	switch (Beat.Phase)
	{
	case FBIBossAttackBeat::EPhase::Windup:
		StartAttackWindup(*Boss, *Target, Beat, CurrentBeat, SecondsPerBeat);
		break;
	case FBIBossAttackBeat::EPhase::Impact:
		HandleAttackImpact(*Boss, *Target, Beat, CurrentBeat, SecondsPerBeat);
		break;
	case FBIBossAttackBeat::EPhase::Skipped:
		break;
	case FBIBossAttackBeat::EPhase::Finished:
		bCompletedPattern = true;
		HandleAttackFinished(false);
		return;
	}

	if (IsActive() && !bCleaningUpAttack && AttackExecution == Execution)
	{
		ScheduleNextAttackBeat();
	}
}

void UBIBossAttackAbility::HandleAttackImpact(ABIBossCharacter& Boss, APawn& Target, const FBIBossAttackBeat& Beat,
	double CurrentBeat, double SecondsPerBeat)
{
	const bool bHadMontage = bAttackMontageStarted;
	bAttackMontageStarted = bHadMontage && Beat.Followup;

	if (!bHadMontage)
	{
		return;
	}

	UAnimInstance* AnimInstance = Boss.GetMesh()->GetAnimInstance();
	const bool bMovementContact = ResolveMovementContact();
	if (AnimInstance)
	{
		float PlayRate = ActiveAttackPattern->RecoveryPlayRate;
		if (Beat.Followup)
		{
			const double SecondsUntilNextHit = (Beat.FollowupBeat - CurrentBeat) * SecondsPerBeat;
			PlayRate = BIBossAttackMontage::UsesAutoSync(*Beat.Followup)
				? GetFollowupPlayRate(AnimInstance->Montage_GetPosition(ActiveAttackMontage), *Beat.Followup, SecondsUntilNextHit)
				: (Beat.Followup->bAutoSyncToBeat ? 1.f : Beat.Followup->PlayRate);
		}
		AnimInstance->Montage_SetPlayRate(ActiveAttackMontage, PlayRate);
	}

	if (!bMovementContact && CurrentBeat - Beat.HitBeat > MaxHitLatenessBeats)
	{
		return;
	}

	// smooth: 계단을 편 시계로 본 지금 박 위치. 다듬기를 꺼 둔 비교 측정에서도 같은 기준으로 늦음을 잰다.
	const UBIRhythmSubsystem* LogRhythm = GetAttackRhythm();
	UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss hit %d at beat %.3f (target %.3f, smooth %.3f)"), Beat.HitNumber, CurrentBeat, Beat.HitBeat,
		LogRhythm ? LogRhythm->GetSmoothBeat() : -1.0);	if (const FAnimMontageInstance* Instance = AnimInstance && ActiveAttackMontage
		? AnimInstance->GetInstanceForMontage(ActiveAttackMontage) : nullptr)
	{
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss contact pose %d at %.3fs (target %.3fs)"),
			Beat.HitNumber, Instance->GetPosition(), Beat.Hit->ContactTime);
	}
	const BIBossAttackHit::FAppliedDamage Damage = BIBossAttackHit::Apply(*this, Boss, Target, *Beat.Hit,
		ActiveAttackPattern->DamageEffect, bMovementContact);
	if (Damage.Spec.IsValid())
	{
		if (ABIPlayerCharacter* Player = Cast<ABIPlayerCharacter>(&Target))
		{
			Player->PlayHitReaction(Beat.Hit->HitReaction, UsedLightReactions);
		}
		OnDamageApplied(*Beat.Hit, Beat.HitBeat, *Damage.TargetASC, *Damage.Spec.Data);
	}
}

void UBIBossAttackAbility::StartAttackWindup(ABIBossCharacter& Boss, APawn& Target, const FBIBossAttackBeat& Beat,
	double CurrentBeat, double SecondsPerBeat)
{
	const FBIBossPatternHit& Hit = *Beat.Hit;
	if (!Hit.Sequence)
	{
		return;
	}

	const double SecondsUntilHit = (Beat.HitBeat - CurrentBeat) * SecondsPerBeat;
	const uint32 Execution = AttackExecution;
	UAnimMontage* Montage = PlayAttackMontage(Boss, Hit, SecondsUntilHit);
	if (!IsActive() || bCleaningUpAttack || AttackExecution != Execution)
	{
		if (Montage)
		{
			if (UAnimInstance* AnimInstance = Boss.GetMesh()->GetAnimInstance())
			{
				AnimInstance->Montage_Stop(0.12f, Montage);
			}
		}
		return;
	}

	ActiveAttackMontage = Montage;
	bAttackMontageStarted = ActiveAttackMontage != nullptr;
	if (!bAttackMontageStarted)
	{
		return;
	}

	LockAttackFacing(Boss, Target);	OnWindupStarted(Boss, Target, Hit, *ActiveAttackMontage, CurrentBeat, Beat.HitBeat);
}

UAnimMontage* UBIBossAttackAbility::PlayAttackMontage(ABIBossCharacter& Boss, const FBIBossPatternHit& Hit,
	double SecondsUntilHit) const
{
	UAnimInstance* AnimInstance = Boss.GetMesh()->GetAnimInstance();
	if (!AnimInstance)
	{
		return nullptr;
	}

	const UAnimMontage* PreviousMontage = ActiveAttackMontage && AnimInstance->Montage_IsActive(ActiveAttackMontage)
		? ActiveAttackMontage.Get() : nullptr;
	const BIBossAttackMontage::FPlaybackSettings Settings = BIBossAttackMontage::CalculatePlaybackSettings(
		Hit, PreviousMontage, SecondsUntilHit);
	return AnimInstance->PlaySlotAnimationAsDynamicMontage_WithBlendSettings(
		Hit.Sequence, TEXT("DefaultSlot"), Settings.BlendIn, Settings.BlendOut, Settings.PlayRate, 1, -1.f, Settings.StartTime);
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

void UBIBossAttackAbility::RestoreControllerRotation(ABIBossCharacter& Boss)
{
	if (bRestoreControllerRotation)
	{
		Boss.GetCharacterMovement()->bUseControllerDesiredRotation = true;
		bRestoreControllerRotation = false;
	}
}
