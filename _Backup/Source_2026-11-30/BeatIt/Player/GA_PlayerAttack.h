#pragma once

#include "CoreMinimal.h"
#include "Player/GA_PlayerAbilityBase.h"
#include "GA_PlayerAttack.generated.h"

class UAnimSequenceBase;
class UGameplayEffect;

/**
 * 플레이어 맨손 공격: 선딜(Windup) → 판정(Active) → 후딜(Recovery).
 * 판정은 Active 시작 시점에 1회. 기본값은 약공격(빠른 주먹), 강공격은 하위 클래스.
 */
UCLASS()
class BEATIT_API UGA_PlayerAttack : public UGA_PlayerAbilityBase
{
	GENERATED_BODY()

public:
	UGA_PlayerAttack();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	void PerformHit();

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	FName AttackName = TEXT("Jab");

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Timing", meta = (ClampMin = "0"))
	float WindupSeconds = 0.12f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Timing", meta = (ClampMin = "0"))
	float ActiveSeconds = 0.08f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Timing", meta = (ClampMin = "0"))
	float RecoverySeconds = 0.25f;

	/** 판정 구 중심: 캐릭터 앞쪽 거리(cm). 0이면 몸 중심(회전 공격). */
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Hit")
	float ForwardDistance = 90.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Hit")
	float Radius = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Hit")
	float HealthDamage = 5.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Hit")
	float PoiseDamage = 10.f;

	/** (선택) 비우면 UGE_BeatItDamage. */
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Hit")
	TSubclassOf<UGameplayEffect> HitEffect;

	/** 공격 모션(Sequence 또는 Montage). 지정하면 선딜 = (AnimHitTime - AnimStartTime) / AnimPlayRate. */
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Animation")
	TObjectPtr<UAnimSequenceBase> Animation;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Animation", meta = (ClampMin = "0.05"))
	float AnimPlayRate = 1.f;

	/** 애니메이션 재생 시작 위치(초). 앞부분(차지 등)을 건너뛸 때. */
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Animation", meta = (ClampMin = "0"))
	float AnimStartTime = 0.f;

	/** 애니메이션 안에서 타격이 닿는 시각(초, 원본 속도 기준). */
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Animation", meta = (ClampMin = "0"))
	float AnimHitTime = 0.f;

	float GetWindupSeconds() const;
};

/** 강공격: 회전 발차기. 후딜이 길고 몸 주변 넓은 범위. */
UCLASS()
class BEATIT_API UGA_PlayerHeavyAttack : public UGA_PlayerAttack
{
	GENERATED_BODY()

public:
	UGA_PlayerHeavyAttack();
};
