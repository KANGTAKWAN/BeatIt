#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BossPatternData.generated.h"

class UAnimSequenceBase;
class UGameplayEffect;
class UGA_BossPattern;

/** 패턴 안의 타격 1회. */
USTRUCT(BlueprintType)
struct FBossPatternHit
{
	GENERATED_BODY()

	/** 패턴 시작 박 기준 오프셋(박). 정박 = 정수, 엇박 = 소수(예: 1.5 = 2박과 3박 사이). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	float BeatOffset = 2.f;

	/** 판정 구 중심: 보스 앞쪽 거리(cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	float ForwardDistance = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	float Radius = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	float HealthDamage = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	float PoiseDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	FName DebugLabel;

	/** (선택) 이 타격의 모션. 재생 속도를 조절해 AnimHitTime이 예약된 박에 오도록 맞춘다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> Animation;

	/** 모션 재생 시작 위치(초). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0"))
	float AnimStartTime = 0.f;

	/** 모션 안에서 타격이 닿는 시각(초, 원본 속도 기준). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0"))
	float AnimHitTime = 0.5f;

	/** 이 속도일 때의 예고 길이를 기준으로 모션 시작 시점을 정한다. 실제 속도는 남은 시간에 맞춰 보정. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.1"))
	float PreferredPlayRate = 1.f;
};

/**
 * 보스 공격 패턴 1개. 패턴 = 박 오프셋에 배치된 타격 목록.
 *
 * 박 번호 예시(기획서 기준, 시작 박 = 1박 = 오프셋 0):
 *   내려찍기       : 타격 오프셋 2.0          (3박)
 *   두 번 휘두르기 : 타격 오프셋 1.0, 3.0     (2박, 4박)
 *   엇박 쓸기      : 타격 오프셋 1.5          (2박과 3박 사이)
 */
UCLASS(BlueprintType)
class BEATIT_API UBossPatternData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	FText DisplayName;

	/** 이 패턴을 실행할 Ability 클래스. 패턴별 특수 동작이 필요하면 하위 클래스를 지정. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	TSubclassOf<UGA_BossPattern> AbilityClass;

	/** 선택 조건: 대상까지 거리(cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection", meta = (ClampMin = "0"))
	float MinRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection", meta = (ClampMin = "0"))
	float MaxRange = 400.f;

	/** 패턴 선택 시점부터 첫 타격까지 최소 확보할 예고 시간(초). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0"))
	float MinTelegraphSeconds = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing")
	TArray<FBossPatternHit> Hits;

	/** 마지막 타격 이후 후딜(박). 후딜이 끝나야 다음 패턴을 뽑는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0"))
	float RecoveryBeats = 2.f;

	/** 각 타격 몇 박 전부터 보스가 방향 추적을 멈추는지. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0"))
	float LockFacingBeatsBeforeHit = 0.5f;

	/** (선택) 적중 시 적용할 피해 GE. 비우면 UGE_BeatItDamage(타격별 HealthDamage/PoiseDamage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TSubclassOf<UGameplayEffect> HitEffect;

	float GetFirstHitOffset() const;
	float GetLastHitOffset() const;
};
