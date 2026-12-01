#include "Boss/GA_BossPattern.h"

#include "Boss/BossPatternData.h"
#include "GAS/BeatItGameplayTags.h"
#include "GAS/BeatItCombat.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "GameFramework/Character.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "Characters/BeatItAnimUtils.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogBossPattern, Log, All);

UGA_BossPattern::UGA_BossPattern()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;

	SetAssetTags(FGameplayTagContainer(BeatItTags::Ability_Boss_Pattern));
	ActivationBlockedTags.AddTag(BeatItTags::State_Stagger);
	ActivationBlockedTags.AddTag(BeatItTags::State_Dead);
}

const UBossPatternData* UGA_BossPattern::GetPattern() const
{
	return Cast<UBossPatternData>(GetCurrentSourceObject());
}

UBeatItMusicSubsystem* UGA_BossPattern::GetMusic() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UBeatItMusicSubsystem>() : nullptr;
}

void UGA_BossPattern::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	const UBossPatternData* Pattern = GetPattern();
	UBeatItMusicSubsystem* Music = GetMusic();
	if (!Pattern || Pattern->Hits.Num() == 0 || !Music || !Music->IsSongRunning() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, false, /*bWasCancelled*/ true);
		return;
	}

	StartBeat = Music->FindNextStartBeat(Pattern->GetFirstHitOffset(), Pattern->MinTelegraphSeconds);

	PendingHits.Reset();
	for (int32 i = 0; i < Pattern->Hits.Num(); ++i)
	{
		FPendingBossHit& Pending = PendingHits.AddDefaulted_GetRef();
		Pending.HitIndex = i;
		Pending.TargetBeat = StartBeat + Pattern->Hits[i].BeatOffset;
		Pending.Handle = Music->ScheduleAtBeat(Pending.TargetBeat,
			FOnBeatEvent::CreateUObject(this, &UGA_BossPattern::ExecuteHit, i));
	}

	RecoveryHandle = Music->ScheduleAtBeat(StartBeat + Pattern->GetLastHitOffset() + Pattern->RecoveryBeats,
		FOnBeatEvent::CreateUObject(this, &UGA_BossPattern::OnRecoveryFinished));

	ScheduleHitAnimations();

	UE_LOG(LogBossPattern, Log, TEXT("[%s] 시작: 현재 박 %.2f → 시작 박 %d, 첫 타격 박 %.2f"),
		*Pattern->GetName(), Music->GetCurrentBeat(), StartBeat, StartBeat + Pattern->GetFirstHitOffset());
}

void UGA_BossPattern::ExecuteHit(double TargetBeat, double ActualBeat, int32 HitIndex)
{
	PendingHits.RemoveAll([HitIndex](const FPendingBossHit& P) { return P.HitIndex == HitIndex; });

	const UBossPatternData* Pattern = GetPattern();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UBeatItMusicSubsystem* Music = GetMusic();
	if (!Pattern || !Avatar || !Pattern->Hits.IsValidIndex(HitIndex))
	{
		return;
	}

	const FBossPatternHit& Hit = Pattern->Hits[HitIndex];
	const FVector Center = Avatar->GetActorLocation() + Avatar->GetActorForwardVector() * Hit.ForwardDistance;

	// 판정: 구 안의 다른 ASC 보유 액터
	TArray<UAbilitySystemComponent*> Targets;
	BeatItCombat::FindTargetsInSphere(Avatar, Center, Hit.Radius, Targets);

	bool bAnyHit = false;
	for (UAbilitySystemComponent* Target : Targets)
	{
		const BeatItCombat::EHitResult Result = BeatItCombat::ApplyHit(
			GetAbilitySystemComponentFromActorInfo(), Target, Hit.HealthDamage, Hit.PoiseDamage, Pattern->HitEffect);

		if (Result == BeatItCombat::EHitResult::Dodged)
		{
			UE_LOG(LogBossPattern, Log, TEXT("  %s: 회피(무적)"), *GetNameSafe(Target->GetAvatarActor()));
		}
		else if (Result == BeatItCombat::EHitResult::Hit)
		{
			bAnyHit = true;
			UE_LOG(LogBossPattern, Log, TEXT("  %s: 적중 (체력 -%.0f)"), *GetNameSafe(Target->GetAvatarActor()), Hit.HealthDamage);
		}
	}

	const double ErrorMs = Music ? (ActualBeat - TargetBeat) * Music->GetSecondsPerBeat() * 1000.0 : 0.0;
	UE_LOG(LogBossPattern, Log, TEXT("[%s] 타격 #%d %s: 목표 박 %.3f / 실제 박 %.3f (오차 %+.1f ms)"),
		*Pattern->GetName(), HitIndex, *Hit.DebugLabel.ToString(), TargetBeat, ActualBeat, ErrorMs);

	if (BeatItCombat::ShouldDrawHitboxes())
	{
		DrawDebugSphere(Avatar->GetWorld(), Center, Hit.Radius, 16, bAnyHit ? FColor::Red : FColor::Orange, false, 0.25f, 0, 3.f);
	}
}

void UGA_BossPattern::OnRecoveryFinished(double TargetBeat, double ActualBeat)
{
	RecoveryHandle = 0;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
}

void UGA_BossPattern::ClearSchedule()
{
	if (UBeatItMusicSubsystem* Music = GetMusic())
	{
		for (const FPendingBossHit& Pending : PendingHits)
		{
			Music->CancelScheduled(Pending.Handle);
		}
		Music->CancelScheduled(RecoveryHandle);
		for (FBeatEventHandle AnimHandle : AnimHandles)
		{
			Music->CancelScheduled(AnimHandle);
		}
	}
	AnimHandles.Reset();
	PendingHits.Reset();
	RecoveryHandle = 0;
}

void UGA_BossPattern::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bWasCancelled && PendingHits.Num() > 0)
	{
		UE_LOG(LogBossPattern, Log, TEXT("[%s] 취소: 남은 타격 %d개 제거"),
			GetPattern() ? *GetPattern()->GetName() : TEXT("?"), PendingHits.Num());
	}

	// 경직·재도전 등으로 끝나도 판정이 남지 않도록 예약을 전부 지운다.
	ClearSchedule();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_BossPattern::ScheduleHitAnimations()
{
	const UBossPatternData* Pattern = GetPattern();
	UBeatItMusicSubsystem* Music = GetMusic();
	if (!Pattern || !Music)
	{
		return;
	}

	const double Now = Music->GetCurrentBeat();
	const double SecondsPerBeat = Music->GetSecondsPerBeat();

	// 타격 순서대로: 이전 타격이 끝난 뒤에만 다음 모션을 시작할 수 있다.
	TArray<int32> Order;
	for (int32 i = 0; i < Pattern->Hits.Num(); ++i) Order.Add(i);
	Order.Sort([Pattern](int32 A, int32 B) { return Pattern->Hits[A].BeatOffset < Pattern->Hits[B].BeatOffset; });

	double EarliestStart = Now;
	for (int32 HitIndex : Order)
	{
		const FBossPatternHit& Hit = Pattern->Hits[HitIndex];
		const double HitBeat = StartBeat + Hit.BeatOffset;
		if (Hit.Animation && Hit.AnimHitTime > Hit.AnimStartTime)
		{
			const double LeadBeats = (Hit.AnimHitTime - Hit.AnimStartTime) / Hit.PreferredPlayRate / SecondsPerBeat;
			const double CueBeat = FMath::Max(EarliestStart, HitBeat - LeadBeats);

			if (CueBeat <= Now)
			{
				PlayHitAnimation(CueBeat, Now, HitIndex, HitBeat);
			}
			else
			{
				AnimHandles.Add(Music->ScheduleAtBeat(CueBeat,
					FOnBeatEvent::CreateUObject(this, &UGA_BossPattern::PlayHitAnimation, HitIndex, HitBeat)));
			}
		}
		EarliestStart = HitBeat;
	}
}

void UGA_BossPattern::PlayHitAnimation(double TargetBeat, double ActualBeat, int32 HitIndex, double HitBeat)
{
	const UBossPatternData* Pattern = GetPattern();
	UBeatItMusicSubsystem* Music = GetMusic();
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Pattern || !Music || !Character || !Pattern->Hits.IsValidIndex(HitIndex))
	{
		return;
	}

	const FBossPatternHit& Hit = Pattern->Hits[HitIndex];
	const double SecondsUntilHit = FMath::Max(0.05, (HitBeat - ActualBeat) * Music->GetSecondsPerBeat());

	// 모션의 타격 프레임이 예약된 박에 오도록 속도를 맞춘다.
	BeatItAnim::FPlayParams Params;
	Params.PlayRate = FMath::Clamp(float((Hit.AnimHitTime - Hit.AnimStartTime) / SecondsUntilHit), 0.3f, 3.f);
	Params.StartTime = Hit.AnimStartTime;
	Params.BlendIn = 0.08f;
	Params.BlendOut = 0.3f;
	BeatItAnim::Play(Character, Hit.Animation, Params);
}
