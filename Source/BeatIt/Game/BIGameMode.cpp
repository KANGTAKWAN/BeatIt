#include "Game/BIGameMode.h"

#include "Game/BIGameState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"
#include "Title/BIArenaPreloadSubsystem.h"
#include "Rhythm/BIRhythmSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIMatch, Log, All);

ABIGameMode::ABIGameMode()
{
	// 이 클래스의 코드가 ABIGameState에 의존하므로 C++에서 고정한다.
	// PlayerController 등 에셋 쪽 클래스는 BP_BIGameMode에서 지정한다.
	GameStateClass = ABIGameState::StaticClass();
	TitleLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/BeatIt/Maps/Lvl_BeatItTitle.Lvl_BeatItTitle")));
}

void ABIGameMode::StartPlay()
{
	Super::StartPlay();

	if (ABIGameState* State = GetGameState<ABIGameState>(); State && !State->IsMatchOver())
	{
		GetWorld()->GetSubsystem<UBIRhythmSubsystem>()->StartBeatClock();
		GetGameInstance()->GetSubsystem<UBIArenaPreloadSubsystem>()->Release();
	}
}

void ABIGameMode::ReportDeath(APawn* DeadPawn)
{
	if (!DeadPawn || IsMatchOver())
	{
		return;
	}
	EndMatch(!DeadPawn->IsPlayerControlled());
}

void ABIGameMode::RestartMatch()
{
	if (!IsMatchOver())
	{
		return;
	}
	UE_LOG(LogBIMatch, Log, TEXT("재도전: 레벨 재로드"));
	// 현재 맵을 "?Restart"로 다시 연다 → 모든 액터·상태가 처음부터.
	// (AGameMode::RestartGame과 같은 동작. AGameModeBase에는 그 함수가 없다.)
	GetWorld()->ServerTravel(TEXT("?Restart"), /*bAbsolute=*/false);
}

void ABIGameMode::ReturnToTitle()
{
	if (!IsMatchOver())
	{
		return;
	}
	if (TitleLevel.IsNull())
	{
		UE_LOG(LogBIMatch, Warning, TEXT("TitleLevel이 지정되지 않아 타이틀로 갈 수 없음"));
		return;
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, TitleLevel);
}

void ABIGameMode::BIDebugEndFight(bool bPlayerWon)
{
	if (IsMatchOver())
	{
		UE_LOG(LogBIMatch, Warning, TEXT("이미 경기가 끝나서 무시"));
		return;
	}
	EndMatch(bPlayerWon);
}

void ABIGameMode::EndMatch(bool bPlayerWon)
{
	ABIGameState* State = GetGameState<ABIGameState>();
	if (!State)
	{
		return;
	}

	UE_LOG(LogBIMatch, Log, TEXT("경기 종료: %s"), bPlayerWon ? TEXT("승리") : TEXT("패배"));
	GetWorld()->GetSubsystem<UBIRhythmSubsystem>()->StopBeatClock();
	State->EndMatch(bPlayerWon);
}

bool ABIGameMode::IsMatchOver() const
{
	const ABIGameState* State = GetGameState<ABIGameState>();
	return State && State->IsMatchOver();
}
