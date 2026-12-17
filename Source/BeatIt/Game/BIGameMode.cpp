#include "Game/BIGameMode.h"

#include "Game/BIGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Player/BIPlayerController.h"
#include "Rhythm/BIRhythmSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIMatch, Log, All);

namespace
{
	/**
	 * 재도전으로 다시 연 레벨에 붙는 옵션. 있으면 타이틀을 건너뛴다.
	 * "Restart"는 쓰면 안 된다: 엔진(UEngine::Browse)이 예약한 이름이라 URL을 직전 URL로 바꿔 옵션이 사라진다.
	 */
	const TCHAR* RetryOption = TEXT("Retry");
}

ABIGameMode::ABIGameMode()
{
	// 이 클래스의 코드가 ABIGameState에 의존하므로 C++에서 고정한다.
	// PlayerController 등 에셋 쪽 클래스는 BP_BIGameMode에서 지정한다.
	GameStateClass = ABIGameState::StaticClass();
}

void ABIGameMode::StartPlay()
{
	Super::StartPlay();

	// 타이틀은 아레나 위에 덮는 UI다. 레벨이 이미 로드되어 있어 시작 버튼을 누르면 바로 시작한다.
	if (UGameplayStatics::HasOption(OptionsString, RetryOption))
	{
		StartMatch();
		return;
	}
	for (TActorIterator<ABIPlayerController> It(GetWorld()); It; ++It)
	{
		It->ShowTitle();
	}
}

void ABIGameMode::StartMatch()
{
	ABIGameState* State = GetGameState<ABIGameState>();
	if (!State || State->IsMatchStarted() || State->IsMatchOver())
	{
		return;
	}
	UE_LOG(LogBIMatch, Log, TEXT("경기 시작"));
	GetWorld()->GetSubsystem<UBIRhythmSubsystem>()->StartBeatClock();
	State->StartMatch();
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
	// 현재 맵을 "?Retry"로 다시 연다 → 모든 액터·상태가 처음부터, 타이틀 없이 바로 시작.
	GetWorld()->ServerTravel(FString::Printf(TEXT("?%s"), RetryOption), /*bAbsolute=*/false);
}

void ABIGameMode::ReturnToTitle()
{
	// 결과 화면과 전투 중 일시정지 메뉴 양쪽에서 부른다. 옵션 없이 같은 맵을 다시 연다 → StartPlay에서 타이틀을 띄운다.
	UGameplayStatics::OpenLevel(this, FName(UGameplayStatics::GetCurrentLevelName(this)));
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
