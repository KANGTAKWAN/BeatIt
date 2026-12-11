#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> Sequence;

	/** 이전 타격에서 시작한 애니메이션을 이어서 재생한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	bool bContinuePreviousAnimation = false;

	/** 원본 모션에서 타격이 닿는 시각(초). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.01", Units = "s"))
	float ContactTime = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0"))
	float Damage = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	float ForwardOffset = 125.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	FVector BoxExtent = FVector(125.f, 105.f, 100.f);
};

UCLASS(BlueprintType)
class BEATIT_API UBIBossAttackPattern : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 박 오프셋 순서대로 배치한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	TArray<FBIBossPatternHit> Hits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = "0"))
	double RecoveryBeats = 2.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	TSubclassOf<UGameplayEffect> DamageEffect;
};
