#include "Boss/BIStateTreeAttackTask.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "Boss/BIBossCharacter.h"
#include "GAS/Abilities/BIBossAttackAbility.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FBIStateTreeAttackTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ABIBossCharacter* Boss = Data.AIController ? Cast<ABIBossCharacter>(Data.AIController->GetPawn()) : nullptr;
	if (!Boss)
	{
		return EStateTreeRunStatus::Failed;
	}

	UAbilitySystemComponent* ASC = Boss->GetAbilitySystemComponent();
	const FGameplayAbilitySpec* Attack = ASC->FindAbilitySpecFromClass(Boss->GetAttackAbilityClass());
	UBIBossAttackAbility* AttackAbility = Attack ? Cast<UBIBossAttackAbility>(Attack->GetPrimaryInstance()) : nullptr;
	if (!AttackAbility)
	{
		return EStateTreeRunStatus::Failed;
	}

	const FGameplayAbilitySpecHandle AttackHandle = Attack->Handle;
	if (!AttackAbility->TryActivatePreparedAttackPattern(*ASC, AttackHandle))
	{
		return EStateTreeRunStatus::Failed;
	}

	Data.AbilitySystem = ASC;
	Data.AttackHandle = AttackHandle;
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBIStateTreeAttackTask::Tick(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const UAbilitySystemComponent* ASC = Data.AbilitySystem.Get();
	const FGameplayAbilitySpec* Attack = ASC ? ASC->FindAbilitySpecFromHandle(Data.AttackHandle) : nullptr;
	return Attack && Attack->IsActive() ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

void FBIStateTreeAttackTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (UAbilitySystemComponent* ASC = Data.AbilitySystem.Get())
	{
		ASC->CancelAbilityHandle(Data.AttackHandle);
	}
	Data.AbilitySystem.Reset();
	Data.AttackHandle = FGameplayAbilitySpecHandle();
}
