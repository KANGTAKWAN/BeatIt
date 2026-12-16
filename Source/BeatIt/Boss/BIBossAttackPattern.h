#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Player/BIHitReaction.h"
#include "BIBossAttackPattern.generated.h"

class UAnimSequenceBase;
class UGameplayEffect;

USTRUCT(BlueprintType)
struct FBIBossPatternHit
{
	GENERATED_BODY()

	/** 패턴 시작 박 기준 타격 시점. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0"))
	double BeatOffset = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.01"))
	double WindupBeats = 1.0;

	/** 예고 박에 수직으로 뛰어올라 타격 박에 착지한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing")
	bool bJumpOnWindup = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "1.0", EditCondition = "bJumpOnWindup"))
	float WindupJumpHeightMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> Sequence;

	/** 이전 타격에서 시작한 애니메이션을 이어서 재생한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	bool bContinuePreviousAnimation = false;

	/** 원본 모션에서 타격이 닿는 시각(초). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.01", Units = "s"))
	float ContactTime = 0.35f;

	/** 타격 박에 맞춰 재생 속도를 계산한다. 꺼도 피해 판정은 원래 박에 발생한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	bool bAutoSyncToBeat = true;

	/** 이 타격까지의 수동 재생 배속. 새 모션은 처음부터 재생한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.01", EditCondition = "!bAutoSyncToBeat"))
	float PlayRate = 1.f;

	/** 자동 동기화 시 허용할 최대 재생 배속. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.01", EditCondition = "bAutoSyncToBeat"))
	float MaxPlayRate = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0"))
	float Damage = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	EBIHitReaction HitReaction = EBIHitReaction::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0"))
	float DamagePerBeat = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0"))
	int32 DamageOverTimeBeats = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	float ForwardOffset = 125.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	FVector BoxExtent = FVector(125.f, 105.f, 100.f);};

UCLASS(BlueprintType)
class BEATIT_API UBIBossAttackPattern : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 박 오프셋 순서대로 배치한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	TArray<FBIBossPatternHit> Hits;

	/** 기본 근접 거리 대신 사용하는 수평 공격 시작 거리(cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = "0"))
	float AttackStartRange = 0.f;

	/** 구르기 타격 박 이후 보스의 불꽃을 유지할 박 수. 플레이어 화상 피해와 무관하다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Fire", meta = (ClampMin = "0"))
	double BossFireLingerBeats = 4.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = "0"))
	double RecoveryBeats = 2.0;

	/** 연속 모션의 마지막 타격 이후 재생 배속. 회복 박 수는 바뀌지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = "0.01"))
	float RecoveryPlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	TSubclassOf<UGameplayEffect> DamageEffect;
};
