#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Boss/BIBossPreparationFinsTiming.h"
#include "BIBossAIController.generated.h"

class UStateTreeAIComponent;
class UBIAITask_BossPreparation;
class UAnimSequenceBase;

/**
 * 보스 AI의 "몸체": 빙의, 플레이어 바라보기, 경기 종료 시 정지. 무엇을 할지(추격·공격)는 StateTree가 정한다.
 * - 준비 태스크가 끝나면 StateTreeComponent의 StateTree(ST_BIBoss)를 시작한다.
 * - TargetPlayer: 추격 대상. 추격 태스크(FBIStateTreeChaseTask)가 컨트롤러에서 직접 읽는다.
 * - 플레이어를 늘 바라본다(SetFocus). 보스는 컨트롤러 회전을 따라 몸을 돌린다(ABIBossCharacter).
 * StateTree 에셋은 BP 하위 클래스(BP_BIBossAIController)의 StateTreeComponent에서 지정한다.
 */
UCLASS()
class BEATIT_API ABIBossAIController : public AAIController
{
	GENERATED_BODY()

public:
	ABIBossAIController();

	/** 추격·공격 대상(플레이어 폰). BeginPlay에서 정해진다. 바라보는 대상(SetFocus)과 쫓는 대상이 이 하나로 같다. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "BI|AI")
	TObjectPtr<APawn> TargetPlayer;

#pragma region Lifecycle
protected:
	/** 플레이어를 찾아 바라본 뒤 StateTree를 시작한다(컴포넌트 BeginPlay가 Super 안에서 돈다). */
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
#pragma endregion

#pragma region AI
protected:
	/** 행동을 정하는 StateTree 실행기. 에셋은 BP에서 지정한다. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BI|AI")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;

private:
	void StartPreparation();
	void StopPreparation();
	void HandlePreparationFinished();

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation")
	TSoftObjectPtr<UAnimSequenceBase> PreparationIntro;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation")
	TSoftObjectPtr<UAnimSequenceBase> PreparationIdle;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation")
	TSoftObjectPtr<UAnimSequenceBase> PreparationFinsOpen;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation")
	TSoftObjectPtr<UAnimSequenceBase> PreparationFinsSpread;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation")
	TSoftObjectPtr<UAnimSequenceBase> PreparationFinsClose;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation", meta = (DisplayName = "Fins Blend Time", ClampMin = "0.0", Units = "s"))
	float PreparationFinsBlendTime = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation", meta = (DisplayName = "Fins Spread Blend Time", ClampMin = "0.0", Units = "s"))
	float PreparationFinsSpreadBlendTime = 0.18f;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation", meta = (DisplayName = "Fins Montage Timing"))
	FBIBossPreparationFinsTiming PreparationFinsTiming;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation")
	TSoftObjectPtr<UAnimSequenceBase> PreparationChaseTransition;

	UPROPERTY(EditDefaultsOnly, Category = "BI|AI|Preparation", meta = (ClampMin = "0"))
	float PreparationDistance = 900.f;

	UPROPERTY(Transient)
	TObjectPtr<UBIAITask_BossPreparation> PreparationTask;

	/** 경기가 끝나면 StateTree·이동·바라보기를 모두 멈춘다. */
	UFUNCTION()
	void HandleMatchEnded(bool bPlayerWon);
#pragma endregion
};
