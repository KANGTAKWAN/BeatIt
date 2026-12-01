#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sound/QuartzQuantizationUtilities.h"
#include "BeatItMusicSubsystem.generated.h"

class UBeatItSongData;
class UQuartzClockHandle;
class UAudioComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogBeatItMusic, Log, All);

/** 예약된 박 이벤트 핸들. 0 = 무효. */
using FBeatEventHandle = uint64;

/** (목표 박, 실제 실행 시점의 박) */
DECLARE_DELEGATE_TwoParams(FOnBeatEvent, double /*TargetBeat*/, double /*ActualBeat*/);

DECLARE_MULTICAST_DELEGATE(FOnSongRestarted);

/**
 * 음악 타임라인.
 * - Quartz 클럭으로 곡을 재생하고, 클럭 실행 시간을 박 단위로 환산한다.
 * - 게임플레이는 "박 N에 이 함수를 실행" 형태로 예약하고, 핸들로 취소할 수 있다.
 * 박은 double: 정수 = 정박, 소수 = 세부 박(엇박 0.5 등).
 */
UCLASS()
class BEATIT_API UBeatItMusicSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// UTickableWorldSubsystem
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 곡과 타임라인을 처음부터 시작(재도전 시에도 호출). 기존 예약은 모두 지운다. */
	UFUNCTION(BlueprintCallable, Category = "BeatIt|Music")
	void StartSong(UBeatItSongData* InSong);

	UFUNCTION(BlueprintCallable, Category = "BeatIt|Music")
	void RestartSong();

	UFUNCTION(BlueprintCallable, Category = "BeatIt|Music")
	void StopSong();

	UFUNCTION(BlueprintPure, Category = "BeatIt|Music")
	bool IsSongRunning() const { return bSongRunning; }

	/** 곡 재생 시작 기준 경과 시간(초). */
	UFUNCTION(BlueprintPure, Category = "BeatIt|Music")
	double GetSongTimeSeconds() const { return SmoothedSongTime; }

	/** 현재 박(소수 포함). 첫 다운비트 이전이면 음수. */
	UFUNCTION(BlueprintPure, Category = "BeatIt|Music")
	double GetCurrentBeat() const;

	UFUNCTION(BlueprintPure, Category = "BeatIt|Music")
	double GetSecondsPerBeat() const;

	double BeatToSongTime(double Beat) const;
	double SongTimeToBeat(double SongTime) const;

	/**
	 * 현재 이후의 정박 중, 그 박 + FirstHitOffsetBeats 의 타격이
	 * 지금으로부터 MinTelegraphSeconds 이상 뒤에 오는 가장 이른 박을 돌려준다.
	 */
	int32 FindNextStartBeat(double FirstHitOffsetBeats, double MinTelegraphSeconds) const;

	FBeatEventHandle ScheduleAtBeat(double Beat, FOnBeatEvent Callback);
	void CancelScheduled(FBeatEventHandle Handle);
	void CancelAllScheduled();

	FOnSongRestarted OnSongRestarted;

private:
	UFUNCTION()
	void HandleQuantizedPlayEvent(EQuartzCommandDelegateSubType EventType, FName Name);

	void EnsureClock();
	void FireDueEvents();
	void DrawBeatDebug() const;

	struct FScheduledBeatEvent
	{
		FBeatEventHandle Handle = 0;
		double Beat = 0.0;
		FOnBeatEvent Callback;
	};

	UPROPERTY(Transient)
	TObjectPtr<UBeatItSongData> Song;

	UPROPERTY(Transient)
	TObjectPtr<UQuartzClockHandle> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;

	TArray<FScheduledBeatEvent> Scheduled;
	/** 이번 프레임에 실행 중인 이벤트(실행 도중 취소 반영용). */
	TArray<FScheduledBeatEvent> Dispatching;
	FBeatEventHandle NextHandle = 1;
	int32 ClockSerial = 0;

	bool bSongRunning = false;

	/** Quartz 실행 시간은 오디오 버퍼 단위로 갱신되므로, 프레임 사이를 보간해 단조 증가시킨다. */
	double LastRawClockTime = -1.0;
	double SmoothedSongTime = 0.0;
	/** 곡이 실제로 시작된 클럭 시각(초). */
	double SongStartClockTime = 0.0;
};
