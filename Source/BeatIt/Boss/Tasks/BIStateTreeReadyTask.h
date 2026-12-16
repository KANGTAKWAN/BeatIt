#pragma once

#include "CoreMinimal.h"
#include "Boss/BIBossPreparationFinsTiming.h"
#include "Tasks/StateTreeAITask.h"
#include "BIStateTreeReadyTask.generated.h"

class AAIController;
class UAnimMontage;
class UAnimSequenceBase;

enum class EBIBossReadyPhase : uint8 { WaitingForAnimation, Intro, Idle, ChaseTransition };

USTRUCT()
struct FBIStateTreeReadyTaskInstanceData
{
	GENERATED_BODY()

	/** 이 StateTree를 돌리는 AI 컨트롤러(스키마가 자동으로 채운다). 애니메이션 설정도 여기서 읽는다. */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	// 아래는 실행 중 상태. 애니메이션은 EnterState에서 컨트롤러의 설정을 불러 채운다.
	UPROPERTY()
	TObjectPtr<UAnimSequenceBase> IntroAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequenceBase> FinsOpenAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequenceBase> FinsSpreadPose;

	UPROPERTY()
	TObjectPtr<UAnimSequenceBase> FinsCloseAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequenceBase> ChaseTransitionAnimation;

	UPROPERTY()
	TObjectPtr<UAnimMontage> PreparationMontage;

	UPROPERTY()
	TObjectPtr<UAnimMontage> IdleMontage;

	UPROPERTY()
	TObjectPtr<UAnimMontage> FinsMontage;

	float FinsBlendTime = 0.f;
	float FinsSpreadBlendTime = 0.f;
	FBIBossPreparationFinsTiming FinsTiming;
	double LastFinsUpdateBeat = -1.0;
	EBIBossReadyPhase Phase = EBIBossReadyPhase::WaitingForAnimation;
	bool bFinsOpen = false;
	bool bBlendFromIntroToIdle = false;
	bool bBlendFromIntroToFins = false;
	/** 등장 애니메이션을 첫 프레임에 멈춰 두고 BGM 시작을 기다리는 중. */
	bool bIntroWaitingForClock = false;
};

/**
 * 보스 등장 연출: 등장(LevelStart) → 대기 동작과 지느러미 박자 연출 → 25박에 아이들 브레이크.
 * 아이들 브레이크가 끝나면 플레이어를 대상으로 정하고(ABIBossAIController::AcquireTarget) 성공한다.
 * 실행 중에는 보스가 맞지 않는다(State.Invulnerable).
 * 애니메이션은 박자 위치에 맞춰 재생해, 게임이 멈칫해도 BGM과 어긋나지 않는다.
 */
USTRUCT(meta = (DisplayName = "BI Boss Ready", Category = "BI|AI"))
struct BEATIT_API FBIStateTreeReadyTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBIStateTreeReadyTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
