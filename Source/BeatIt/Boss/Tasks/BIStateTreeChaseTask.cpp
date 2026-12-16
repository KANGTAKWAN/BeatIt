#include "Boss/Tasks/BIStateTreeChaseTask.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "Boss/BIBossCharacter.h"
#include "Boss/BIBossAIController.h"
#include "GAS/Abilities/BIBossAttackAbility.h"
#include "Navigation/PathFollowingComponent.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FBIStateTreeChaseTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	APawn* Target = ResolveTarget(Data);
	if (!Data.AIController || !Target)
	{
		return EStateTreeRunStatus::Failed; // 컨트롤러가 없거나 쫓을 대상(플레이어)이 없음
	}
	return UpdateChase(Data, *Target);
}

EStateTreeRunStatus FBIStateTreeChaseTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	APawn* Target = ResolveTarget(Data);
	if (!Data.AIController || !Target)
	{
		return EStateTreeRunStatus::Failed;
	}
	return UpdateChase(Data, *Target);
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

APawn* FBIStateTreeChaseTask::ResolveTarget(const FInstanceDataType& Data)
{
	const ABIBossAIController* BossController = Cast<ABIBossAIController>(Data.AIController);
	return BossController ? BossController->TargetPlayer.Get() : nullptr;
}

EStateTreeRunStatus FBIStateTreeChaseTask::UpdateChase(FInstanceDataType& Data, APawn& Target)
{
	APawn* Pawn = Data.AIController->GetPawn();
	if (!Pawn)
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.DistanceToTarget = FVector::Dist2D(Pawn->GetActorLocation(), Target.GetActorLocation());

	// 내비게이션은 이 거리에 두 캐릭터의 충돌 캡슐 반경을 더한다.
	constexpr float AcceptanceRadius = UBIBossAttackAbility::MeleeAcceptanceRadius;
	// 56박 전에는 돌진 사거리에서도 멈추지 않고 근접 거리까지 추격한다.
	constexpr double FirstAttackBeat = 56.0;
	const UBIRhythmSubsystem* Rhythm = Pawn->GetWorld()->GetSubsystem<UBIRhythmSubsystem>();
	ABIBossCharacter* Boss = Cast<ABIBossCharacter>(Pawn);
	bool bAttackPending = false;
	if (Boss && Rhythm && Rhythm->IsBeatClockRunning() && Rhythm->GetCurrentBeat() >= FirstAttackBeat)
	{
		UAbilitySystemComponent* ASC = Boss->GetAbilitySystemComponent();
		if (const FGameplayAbilitySpec* Attack = ASC->FindAbilitySpecFromHandle(Boss->PrepareAttackAbility()))
		{
			UGameplayAbility* AbilityInstance = Attack->GetPrimaryInstance();
			UBIBossAttackAbility* AttackAbility = Cast<UBIBossAttackAbility>(AbilityInstance);
			bAttackPending = true;
			const bool bInExtendedRange = AttackAbility && AttackAbility->IsInExtendedAttackRange(Data.DistanceToTarget);
			const bool bInAttackRange = bInExtendedRange || Data.AIController->GetPathFollowingComponent()->HasReached(
				Target, EPathFollowingReachMode::OverlapAgentAndGoal, AcceptanceRadius);
			if (bInAttackRange && AbilityInstance && AbilityInstance->CanActivateAbility(Attack->Handle, ASC->AbilityActorInfo.Get()))
			{
				return EStateTreeRunStatus::Succeeded;
			}
			if (bInExtendedRange)
			{
				// 박자 클록이 준비되는 동안 돌진 거리를 유지한다.
				if (Data.AIController->GetMoveStatus() == EPathFollowingStatus::Moving)
				{
					Data.AIController->StopMovement();
				}
				return EStateTreeRunStatus::Running;
			}
		}
	}

	// MoveToActor는 움직이는 대상을 계속 따라가다가 교전 거리에 닿으면 스스로 멈춘다.
	if (Data.AIController->GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		return EStateTreeRunStatus::Running;
	}
	// 재추격에도 캡슐 반경을 포함한 같은 거리 기준을 사용한다.
	// 공격할 차례면 여유 거리 없이 공격 거리까지 다시 붙는다(여유 거리 안에서 공격도 이동도 안 하고 서 있지 않게).
	const float ResumeRadius = AcceptanceRadius + (bAttackPending ? 0.f : Data.ResumeSlack);
	if (!Data.AIController->GetPathFollowingComponent()->HasReached(
		Target, EPathFollowingReachMode::OverlapAgentAndGoal, ResumeRadius))
	{
		Data.AIController->MoveToActor(&Target, AcceptanceRadius);
	}
	return EStateTreeRunStatus::Running;
}
