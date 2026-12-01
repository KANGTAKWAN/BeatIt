#include "BeatItGameMode.h"

#include "Music/BeatItMusicSubsystem.h"
#include "Music/BeatItSongData.h"
#include "Characters/BeatItCharacterBase.h"
#include "Player/BeatItPlayerCharacter.h"
#include "UI/BeatItHUD.h"
#include "EngineUtils.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeatItGame, Log, All);

ABeatItGameMode::ABeatItGameMode()
{
	DefaultPawnClass = ABeatItPlayerCharacter::StaticClass();
	HUDClass = ABeatItHUD::StaticClass();
	Song = TSoftObjectPtr<UBeatItSongData>(FSoftObjectPath(TEXT("/Game/BeatIt/Audio/DA_Song_BeatIt.DA_Song_BeatIt")));
}

void ABeatItGameMode::StartPlay()
{
	Super::StartPlay();

	LoadedSong = Song.LoadSynchronous();
	if (!LoadedSong)
	{
		UE_LOG(LogBeatItGame, Warning, TEXT("곡 데이터 없음 → %.0f BPM 무음 클럭으로 진행"), FallbackBPM);
		LoadedSong = NewObject<UBeatItSongData>(this, TEXT("FallbackSong"));
		LoadedSong->BeatsPerMinute = FallbackBPM;
	}

	FightState = EBeatItFightState::Fighting;
	if (UBeatItMusicSubsystem* Music = GetWorld()->GetSubsystem<UBeatItMusicSubsystem>())
	{
		Music->StartSong(LoadedSong);
	}
}

void ABeatItGameMode::HandleCharacterDied(ABeatItCharacterBase* Character)
{
	if (FightState != EBeatItFightState::Fighting || !Character)
	{
		return;
	}

	if (Character->IsPlayerControlled())
	{
		FightState = EBeatItFightState::Lost;
		UE_LOG(LogBeatItGame, Log, TEXT("패배"));
		if (AutoRetryDelayOnLoss > 0.f)
		{
			GetWorldTimerManager().SetTimer(RetryTimer, this, &ABeatItGameMode::RestartFight, AutoRetryDelayOnLoss, false);
		}
	}
	else
	{
		FightState = EBeatItFightState::Won;
		UE_LOG(LogBeatItGame, Log, TEXT("승리"));
	}
}

void ABeatItGameMode::RestartFight()
{
	GetWorldTimerManager().ClearTimer(RetryTimer);

	// 판정 예약이 남지 않도록 캐릭터(Ability 취소)를 먼저 초기화한 뒤 곡을 재시작
	for (TActorIterator<ABeatItCharacterBase> It(GetWorld()); It; ++It)
	{
		It->ResetForRetry();
	}

	if (UBeatItMusicSubsystem* Music = GetWorld()->GetSubsystem<UBeatItMusicSubsystem>())
	{
		Music->RestartSong();
	}

	FightState = EBeatItFightState::Fighting;
	UE_LOG(LogBeatItGame, Log, TEXT("재도전"));
}
