#pragma once

#include "CoreMinimal.h"
#include "Rhythm/BIClockSmoother.h"
#include "Sound/QuartzQuantizationUtilities.h"
#include "Subsystems/WorldSubsystem.h"
#include "BIRhythmSubsystem.generated.h"

class UAudioComponent;
class UQuartzClockHandle;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBIBeatSignature, int64, BeatIndex);
DECLARE_DELEGATE_OneParam(FBIBeatCallback, double /*CurrentBeat*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBIBeatUpdate, double /*CurrentBeat*/);

/** 월드의 정박 이벤트와 현재 박 위치를 제공한다. */
UCLASS(Config = Game)
class BEATIT_API UBIRhythmSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	FSoftObjectPath GetMusicPath() const { return BackgroundMusic.ToSoftObjectPath(); }

	void StartBeatClock();
	void StopBeatClock();

	/** 일시정지 동안 박 위치가 흐르지 않도록 클럭과 배경음악을 함께 멈추거나 다시 재생한다. */
	void SetBeatClockPaused(bool bPaused);

	/** 목표 박에 도달한 첫 게임 틱에 한 번 호출한다. 0은 예약 실패를 뜻한다. */
	uint64 ScheduleAtBeat(double TargetBeat, FBIBeatCallback Callback);
	void CancelScheduledBeat(uint64 Handle);
	FSimpleMulticastDelegate OnBeatClockStopped;
	FBIBeatUpdate OnBeatUpdated;

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintPure, Category = "BI|Rhythm")
	bool IsBeatClockRunning() const { return bBeatClockRunning; }

	UFUNCTION(BlueprintPure, Category = "BI|Rhythm")
	double GetSecondsPerBeat() const { return 60.0 / BeatsPerMinute; }

	/** 0은 첫 박, 0.5는 첫 박과 두 번째 박 사이. 첫 박 전 및 클럭 정지 시 음수. */
	UFUNCTION(BlueprintPure, Category = "BI|Rhythm")
	double GetCurrentBeat() const;

	/** Quartz 값을 그대로 쓴 박 위치(오디오 묶음마다 약 21ms씩 뛴다). 클럭 정지 시 음수. */
	double GetRawBeat() const;

	/** Quartz의 계단을 편 박 위치(FBIClockSmoother). 클럭 정지 시 음수. bi.Rhythm.SmoothClock이 켜져 있으면 GetCurrentBeat와 같다. */
	double GetSmoothBeat() const;

	/** 여러 정박이 한 프레임에 지나면 가장 최근 정박만 전달한다. */
	UPROPERTY(BlueprintAssignable, Category = "BI|Rhythm")
	FBIBeatSignature OnBeat;

private:
	void DispatchScheduledBeats(double CurrentBeat);

	struct FScheduledBeat
	{
		double TargetBeat;
		FBIBeatCallback Callback;
	};

	static constexpr float BeatsPerMinute = 139.0f;

	UPROPERTY(Config)
	TSoftObjectPtr<USoundBase> BackgroundMusic;

	UFUNCTION()
	void HandleMusicStarted(EQuartzCommandDelegateSubType EventType, FName EventName);

	UFUNCTION()
	void HandleMusicFinished();

	UPROPERTY(Transient)
	TObjectPtr<UQuartzClockHandle> QuartzClock;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;

	bool bBeatClockRunning = false;
	int64 LastBroadcastBeat = -1;
	/** Quartz의 계단을 펴는 계산. 매 틱 갱신해 둔다(GetSmoothBeat). */
	mutable FBIClockSmoother Smoother;
	uint64 NextScheduledBeatHandle = 1;
	TMap<uint64, FScheduledBeat> ScheduledBeats;
};
