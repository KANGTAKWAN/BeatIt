#include "Boss/BIBossAIController.h"

#include "Animation/AnimSequenceBase.h"
#include "Boss/Tasks/BIAITask_BossPreparation.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "Game/BIGameState.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBossAI, Log, All);

ABIBossAIController::ABIBossAIController()
{
	StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeComponent"));
	StateTreeComponent->SetStartLogicAutomatically(false);
	PreparationIntro = TSoftObjectPtr<UAnimSequenceBase>(
		FSoftObjectPath(TEXT("/Game/BeatIt/Animation/AS_BIBossLevelStart.AS_BIBossLevelStart")));
	PreparationIdle = TSoftObjectPtr<UAnimSequenceBase>(
		FSoftObjectPath(TEXT("/Game/BeatIt/Animation/AS_BIBossPreparationIdle.AS_BIBossPreparationIdle")));
	PreparationFinsOpen = TSoftObjectPtr<UAnimSequenceBase>(
		FSoftObjectPath(TEXT("/Game/BeatIt/Animation/AS_BIBossFinsUpLoop.AS_BIBossFinsUpLoop")));
	PreparationFinsSpread = TSoftObjectPtr<UAnimSequenceBase>(
		FSoftObjectPath(TEXT("/Game/BeatIt/Animation/AS_BIBossFinsSpread.AS_BIBossFinsSpread")));
	PreparationFinsClose = TSoftObjectPtr<UAnimSequenceBase>(
		FSoftObjectPath(TEXT("/Game/BeatIt/Animation/AS_BIBossFinsClose.AS_BIBossFinsClose")));
	PreparationChaseTransition = TSoftObjectPtr<UAnimSequenceBase>(
		FSoftObjectPath(TEXT("/Game/BeatIt/Animation/AS_BIBossIdleBreak.AS_BIBossIdleBreak")));
}

#pragma region Lifecycle
void ABIBossAIController::BeginPlay()
{
	StateTreeComponent->SetStartLogicAutomatically(false);
	// 레벨에 놓인 보스는 레벨 로드 중(플레이어 폰보다 먼저) 빙의된다. 플레이어 폰은 BeginPlay 시점에는 있다.
	// StateTree가 시작하기(컴포넌트 BeginPlay = Super 안) 전에 대상을 정해야 첫 이동부터 올바른 곳으로 간다.
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		TargetPlayer = PC->GetPawn();
	}
	if (TargetPlayer)
	{
		SetFocus(TargetPlayer);
	}
	else
	{
		UE_LOG(LogBIBossAI, Warning, TEXT("플레이어 폰을 찾지 못해 보스가 추격하지 않음"));
	}

	if (ABIGameState* GameState = GetWorld()->GetGameState<ABIGameState>())
	{
		GameState->OnMatchEnded.AddDynamic(this, &ABIBossAIController::HandleMatchEnded);
	}

	Super::BeginPlay();
	StartPreparation();
}

void ABIBossAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopPreparation();
	Super::EndPlay(EndPlayReason);
}

void ABIBossAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (HasActorBegunPlay())
	{
		StartPreparation();
	}
}

void ABIBossAIController::OnUnPossess()
{
	StopPreparation();
	StateTreeComponent->StopLogic(TEXT("Boss unpossessed"));
	Super::OnUnPossess();
}
#pragma endregion

#pragma region AI
void ABIBossAIController::StartPreparation()
{
	const ABIGameState* GameState = GetWorld()->GetGameState<ABIGameState>();
	if (!GetPawn() || !GetGameplayTasksComponent() || PreparationTask || (GameState && GameState->IsMatchOver()))
	{
		return;
	}

	PreparationTask = UAITask::NewAITask<UBIAITask_BossPreparation>(*this);
	PreparationTask->Configure(PreparationIntro.LoadSynchronous(), PreparationIdle.LoadSynchronous(), PreparationFinsOpen.LoadSynchronous(),
		PreparationFinsSpread.LoadSynchronous(), PreparationFinsClose.LoadSynchronous(),
		PreparationChaseTransition.LoadSynchronous(), PreparationDistance,
		PreparationFinsBlendTime, PreparationFinsSpreadBlendTime, PreparationFinsTiming);
	PreparationTask->OnPrepared.BindUObject(this, &ABIBossAIController::HandlePreparationFinished);
	PreparationTask->ReadyForActivation();
}

void ABIBossAIController::StopPreparation()
{
	if (UBIAITask_BossPreparation* Task = PreparationTask.Get())
	{
		PreparationTask = nullptr;
		Task->EndTask();
	}
}

void ABIBossAIController::HandlePreparationFinished()
{
	PreparationTask = nullptr;
	const ABIGameState* GameState = GetWorld()->GetGameState<ABIGameState>();
	if (GetPawn() && (!GameState || !GameState->IsMatchOver()))
	{
		StateTreeComponent->StartLogic();
	}
}

void ABIBossAIController::HandleMatchEnded(bool bPlayerWon)
{
	StopPreparation();
	StateTreeComponent->StopLogic(TEXT("Match ended"));
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
}
#pragma endregion
