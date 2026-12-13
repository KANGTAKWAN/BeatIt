#include "Boss/BIBossAIController.h"

#include "Animation/AnimSequenceBase.h"
#include "Boss/Tasks/BIStateTreeReadyTask.h"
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

void ABIBossAIController::AppendPreparationAssets(TArray<FSoftObjectPath>& Assets) const
{
	for (const auto& Animation : {PreparationIntro, PreparationIdle, PreparationFinsOpen,
		PreparationFinsSpread, PreparationFinsClose, PreparationChaseTransition})
	{
		if (!Animation.IsNull())
		{
			Assets.Add(Animation.ToSoftObjectPath());
		}
	}
}

#pragma region AI
void ABIBossAIController::StartPreparation()
{
	const ABIGameState* GameState = GetWorld()->GetGameState<ABIGameState>();
	if (!GetPawn() || !GetGameplayTasksComponent() || PreparationTask || (GameState && GameState->IsMatchOver()))
	{
		return;
	}

	PreparationTask = UAITask::NewAITask<UBIStateTreeReadyTask>(*this);
	PreparationTask->Configure(PreparationIntro.LoadSynchronous(), PreparationIdle.LoadSynchronous(), PreparationFinsOpen.LoadSynchronous(),
		PreparationFinsSpread.LoadSynchronous(), PreparationFinsClose.LoadSynchronous(),
		PreparationChaseTransition.LoadSynchronous(),
		PreparationFinsBlendTime, PreparationFinsSpreadBlendTime, PreparationFinsTiming);
	PreparationTask->OnPrepared.BindUObject(this, &ABIBossAIController::HandlePreparationFinished);
	PreparationTask->ReadyForActivation();
}

void ABIBossAIController::StopPreparation()
{
	if (UBIStateTreeReadyTask* Task = PreparationTask.Get())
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
