#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Music/BeatItMusicSubsystem.h"
#include "GA_BossPattern.generated.h"

class UBossPatternData;
class ABeatItBoss;

/** 예약된 타격 1회의 진행 상태(디버그 표시·방향 고정용). */
struct FPendingBossHit
{
	int32 HitIndex = INDEX_NONE;
	double TargetBeat = 0.0;
	FBeatEventHandle Handle = 0;
};

/**
 * 보스 공격 패턴 실행 Ability.
 * Spec의 SourceObject로 UBossPatternData를 받는다.
 * 활성화 → 시작 박 결정 → 타격·종료를 음악 타임라인에 예약 → 예약 시각에 판정.
 * 취소(경직 등)되면 남은 예약을 모두 지운다.
 */
UCLASS()
class BEATIT_API UGA_BossPattern : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_BossPattern();

	const UBossPatternData* GetPattern() const;
	const TArray<FPendingBossHit>& GetPendingHits() const { return PendingHits; }
	int32 GetStartBeat() const { return StartBeat; }

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** 타격 판정. 지금은 "공격 시늉": 디버그 구 + 로그, HitEffect가 있으면 적용. */
	virtual void ExecuteHit(double TargetBeat, double ActualBeat, int32 HitIndex);

	void OnRecoveryFinished(double TargetBeat, double ActualBeat);

	void ClearSchedule();

	/** 각 타격 모션의 시작 시점을 정해 예약(또는 즉시 재생)한다. */
	void ScheduleHitAnimations();
	void PlayHitAnimation(double TargetBeat, double ActualBeat, int32 HitIndex, double HitBeat);

	UBeatItMusicSubsystem* GetMusic() const;

	TArray<FPendingBossHit> PendingHits;
	FBeatEventHandle RecoveryHandle = 0;
	TArray<FBeatEventHandle> AnimHandles;
	int32 StartBeat = 0;
};
