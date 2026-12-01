#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BeatItGameMode.generated.h"

class UBeatItSongData;
class ABeatItCharacterBase;

UENUM(BlueprintType)
enum class EBeatItFightState : uint8
{
	Fighting,
	Won,
	Lost,
};

/** 보스전 진행: 곡 시작, 승패 판정, 재도전. */
UCLASS()
class BEATIT_API ABeatItGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABeatItGameMode();

	/** 곡과 전투를 처음부터 다시 시작. 콘솔: `RestartFight`, 게임 중 R */
	UFUNCTION(Exec, BlueprintCallable, Category = "BeatIt")
	void RestartFight();

	void HandleCharacterDied(ABeatItCharacterBase* Character);

	UFUNCTION(BlueprintPure, Category = "BeatIt")
	EBeatItFightState GetFightState() const { return FightState; }

protected:
	virtual void StartPlay() override;

	/** 비워 두거나 사운드가 없으면 기본 BPM으로 클럭만 돌린다. 기본값: /Game/BeatIt/Audio/DA_Song_BeatIt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt")
	TSoftObjectPtr<UBeatItSongData> Song;

	UPROPERTY(Transient)
	TObjectPtr<UBeatItSongData> LoadedSong;

	/** Song이 비었을 때 쓰는 BPM(무음 테스트). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt")
	float FallbackBPM = 120.f;

	/** 패배 후 자동 재도전까지(초). 0 이하면 R 입력을 기다린다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BeatIt")
	float AutoRetryDelayOnLoss = 2.f;

private:
	EBeatItFightState FightState = EBeatItFightState::Fighting;
	FTimerHandle RetryTimer;
};
