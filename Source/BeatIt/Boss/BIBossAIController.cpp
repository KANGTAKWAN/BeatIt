#include "Boss/BIBossAIController.h"

#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "Game/BIGameState.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBossAI, Log, All);

ABIBossAIController::ABIBossAIController()
{
	StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeComponent"));
}

#pragma region Lifecycle
void ABIBossAIController::BeginPlay()
{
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
}
#pragma endregion

#pragma region AI
void ABIBossAIController::HandleMatchEnded(bool bPlayerWon)
{
	StateTreeComponent->StopLogic(TEXT("Match ended"));
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
}
#pragma endregion
