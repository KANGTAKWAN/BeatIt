#pragma once

#include "CoreMinimal.h"
#include "Tasks/StateTreeAITask.h"
#include "BIStateTreeChaseTask.generated.h"

class AAIController;

USTRUCT()
struct FBIStateTreeChaseTaskInstanceData
{
	GENERATED_BODY()

	/** 이 StateTree를 돌리는 AI 컨트롤러(스키마가 자동으로 채운다). */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	/** 쫓아갈 대상(선택). 비워 두면 컨트롤러가 ABIBossAIController일 때 그 TargetPlayer를 쓴다. 다른 대상을 쫓게 하려면 바인딩한다. */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> Target = nullptr;

	/** 이 거리 안에 들어오면 멈춘다(교전 거리, cm). */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float EngageDistance = 100.f;

	/** 멈춘 뒤 대상이 이만큼 더 멀어져야 다시 쫓는다(멈춤/출발 반복 방지, cm). */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float ResumeSlack = 50.f;

	/** 대상까지 거리(수평). 다른 노드가 전환 조건 등에 바인딩해 쓸 수 있다. */
	UPROPERTY(EditAnywhere, Category = "Output")
	float DistanceToTarget = 0.f;
};

/**
 * 대상을 자유롭게 쫓는다: 멀면 내비메시로 다가가고, EngageDistance 안이면 멈춰 기다린다.
 * 스스로 끝나지 않는다(Running 유지). 이 상태를 벗어나는 건 상위 StateTree의 전환이 정한다(예: 공격 상태로).
 * 이동만 한다. 바라보는 방향은 ABIBossAIController가 SetFocus로 맡는다.
 */
USTRUCT(meta = (DisplayName = "BI Chase Target", Category = "BI|AI"))
struct BEATIT_API FBIStateTreeChaseTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBIStateTreeChaseTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

private:
	/** 쫓을 대상: 바인딩·지정된 Target, 없으면 보스 컨트롤러의 TargetPlayer. */
	static AActor* ResolveTarget(const FInstanceDataType& Data);

	/** 거리를 갱신하고, 멀어졌는데 서 있으면 다시 이동 명령을 낸다. */
	static void UpdateChase(FInstanceDataType& Data, AActor& Target);
};
