#pragma once

#include "CoreMinimal.h"
#include "Characters/BeatItCharacterBase.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayTagContainer.h"
#include "BeatItBoss.generated.h"

class UBossPatternData;
class UGA_BossPattern;
class UGameplayAbility;
class UAnimSequenceBase;

/**
 * 첫 보스. 후딜이 끝나면 거리·직전 패턴으로 후보를 추려 무작위로 하나를 실행한다.
 * 후보가 없으면 거리를 조절하며 기다린다. 경직(State.Stagger)되면 진행 중 패턴을 취소한다.
 */
UCLASS()
class BEATIT_API ABeatItBoss : public ABeatItCharacterBase
{
	GENERATED_BODY()

public:
	ABeatItBoss();

	virtual void Tick(float DeltaSeconds) override;
	virtual void ResetForRetry() override;

	/** 테스트용: 지정 시간 동안 경직. 콘솔에서 `ke * DebugStagger 1.5` */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "BeatIt|Debug")
	void DebugStagger(float Seconds = 1.5f);

	/** 진행 중 패턴을 모두 취소하고 선택 상태를 초기화(재도전). */
	UFUNCTION(BlueprintCallable, Category = "BeatIt")
	void ResetCombat();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt|Patterns")
	TArray<TObjectPtr<UBossPatternData>> Patterns;

	/** 거리 조절 시 이동 속도 배율(0~1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt|Movement", meta = (ClampMin = "0", ClampMax = "1"))
	float RepositionInputScale = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt|Movement")
	float TurnRateDegPerSec = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt|Debug")
	bool bDrawTelegraphDebug = true;

	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|Animation")
	TObjectPtr<UAnimSequenceBase> StaggerAnimation;

	/** 자세가 0이 됐을 때 경직 시간(초). 경직이 끝나면 자세 최대치로 회복. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt|Poise", meta = (ClampMin = "0"))
	float PoiseBreakStaggerSeconds = 2.f;

private:
	void GrantPatternAbilities();
	bool TryStartPattern(float DistanceToTarget);
	void Reposition(float DistanceToTarget, const FVector& ToTarget);
	void FaceTarget(const FVector& ToTarget, float DeltaSeconds);
	bool ShouldLockFacing() const;
	void DrawTelegraphs() const;

	void OnAbilityEnded(UGameplayAbility* Ability);
	void OnStaggerTagChanged(const FGameplayTag Tag, int32 NewCount);
	void OnSongRestarted();
	void OnPoiseChanged(const FOnAttributeChangeData& Data);

	AActor* GetTarget() const;

	TMap<TObjectPtr<UBossPatternData>, FGameplayAbilitySpecHandle> PatternHandles;

	UPROPERTY(Transient)
	TObjectPtr<UGA_BossPattern> ActivePattern;

	UPROPERTY(Transient)
	TObjectPtr<UBossPatternData> LastPattern;

	FTimerHandle StaggerTimer;
	FDelegateHandle SongRestartedHandle;
};
