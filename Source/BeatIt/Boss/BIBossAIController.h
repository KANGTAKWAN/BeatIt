#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BIBossAIController.generated.h"

class UStateTreeAIComponent;

/**
 * 보스 AI의 "몸체": 빙의, 플레이어 바라보기, 경기 종료 시 정지. 무엇을 할지(추격·공격)는 StateTree가 정한다.
 * - StateTreeComponent에 지정한 StateTree(ST_BIBoss)가 BeginPlay 때 자동으로 시작한다.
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
#pragma endregion

#pragma region AI
protected:
	/** 행동을 정하는 StateTree 실행기. 에셋은 BP에서 지정한다. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BI|AI")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;

private:
	/** 경기가 끝나면 StateTree·이동·바라보기를 모두 멈춘다. */
	UFUNCTION()
	void HandleMatchEnded(bool bPlayerWon);
#pragma endregion
};
