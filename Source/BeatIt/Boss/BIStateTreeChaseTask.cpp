#include "Boss/BIStateTreeChaseTask.h"

#include "AIController.h"
#include "Boss/BIBossAIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FBIStateTreeChaseTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AActor* Target = ResolveTarget(Data);
	if (!Data.AIController || !Target)
	{
		return EStateTreeRunStatus::Failed; // 컨트롤러가 없거나 쫓을 대상(플레이어)이 없음
	}
	UpdateChase(Data, *Target);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBIStateTreeChaseTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AActor* Target = ResolveTarget(Data);
	if (!Data.AIController || !Target)
	{
		return EStateTreeRunStatus::Failed;
	}
	UpdateChase(Data, *Target);
	return EStateTreeRunStatus::Running;
}

void FBIStateTreeChaseTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	// 다른 상태(공격 등)로 넘어가면 걷던 걸 멈춘다.
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
}

AActor* FBIStateTreeChaseTask::ResolveTarget(const FInstanceDataType& Data)
{
	if (Data.Target)
	{
		return Data.Target;
	}
	const ABIBossAIController* BossController = Cast<ABIBossAIController>(Data.AIController);
	return BossController ? BossController->TargetPlayer.Get() : nullptr;
}

void FBIStateTreeChaseTask::UpdateChase(FInstanceDataType& Data, AActor& Target)
{
	const APawn* Pawn = Data.AIController->GetPawn();
	if (!Pawn)
	{
		return;
	}
	Data.DistanceToTarget = FVector::Dist2D(Pawn->GetActorLocation(), Target.GetActorLocation());

	// 이동 중이면 그대로 둔다: MoveToActor는 움직이는 대상을 따라 경로를 계속 갱신하고, EngageDistance에 닿으면 스스로 멈춘다.
	if (Data.AIController->GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		return;
	}
	// 서 있는데 교전 거리 + 여유보다 멀어졌으면 다시 쫓는다(경계에서 멈춤/출발을 반복하지 않게 여유를 둔다).
	if (Data.DistanceToTarget > Data.EngageDistance + Data.ResumeSlack)
	{
		Data.AIController->MoveToActor(&Target, Data.EngageDistance);
	}
}
