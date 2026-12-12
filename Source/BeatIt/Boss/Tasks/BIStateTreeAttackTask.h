#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "Tasks/StateTreeAITask.h"
#include "BIStateTreeAttackTask.generated.h"

class AAIController;
class UAbilitySystemComponent;

USTRUCT()
struct FBIStateTreeAttackTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	UPROPERTY()
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	FGameplayAbilitySpecHandle AttackHandle;
};

/** 발동한 보스 공격 Ability가 후딜을 끝낼 때까지 공격 상태를 유지한다. */
USTRUCT(meta = (DisplayName = "BI Boss Attack", Category = "BI|AI"))
struct BEATIT_API FBIStateTreeAttackTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBIStateTreeAttackTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
