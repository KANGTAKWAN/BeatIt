#include "Boss/BIBossAIController.h"

#include "Animation/AnimSequenceBase.h"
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
	if (ABIGameState* GameState = GetWorld()->GetGameState<ABIGameState>())
	{
		GameState->OnMatchStarted.AddDynamic(this, &ABIBossAIController::StartBehavior);
		GameState->OnMatchEnded.AddDynamic(this, &ABIBossAIController::HandleMatchEnded);
	}

	Super::BeginPlay();
}

void ABIBossAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (HasActorBegunPlay())
	{
		StartBehavior();
	}
}

void ABIBossAIController::OnUnPossess()
{
	StateTreeComponent->StopLogic(TEXT("Boss unpossessed"));
	Super::OnUnPossess();
}
#pragma endregion

#pragma region AI
void ABIBossAIController::StartBehavior()
{
	const ABIGameState* GameState = GetWorld()->GetGameState<ABIGameState>();
	if (!GetPawn() || StateTreeComponent->IsRunning()
		|| (GameState && (!GameState->IsMatchStarted() || GameState->IsMatchOver())))
	{
		return; // 타이틀 중이거나 경기가 끝났다.
	}
	// StateTree는 준비(등장 연출) 상태부터 시작한다.
	StateTreeComponent->StartLogic();
}

void ABIBossAIController::AcquireTarget()
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	TargetPlayer = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (TargetPlayer)
	{
		SetFocus(TargetPlayer);
	}
	else
	{
		UE_LOG(LogBIBossAI, Warning, TEXT("Boss has no player target at the end of preparation."));
	}
}

void ABIBossAIController::HandleMatchEnded(bool bPlayerWon)
{
	StateTreeComponent->StopLogic(TEXT("Match ended"));
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
}
#pragma endregion
