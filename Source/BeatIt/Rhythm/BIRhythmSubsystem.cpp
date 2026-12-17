#include "Rhythm/BIRhythmSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Guid.h"
#include "Quartz/AudioMixerClockHandle.h"
#include "Quartz/QuartzSubsystem.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIRhythm, Log, All);

namespace
{
	TAutoConsoleVariable<bool> CVarBISmoothClock(
		TEXT("bi.Rhythm.SmoothClock"),
		true,
		TEXT("1: 박 위치에 Quartz의 계단을 편 시계를 쓴다. 0: Quartz 값을 그대로 쓴다(비교 측정용)."));
}

void UBIRhythmSubsystem::StartBeatClock()
{
	StopBeatClock();

	UWorld* World = GetWorld();
	LastBroadcastBeat = -1;
	Smoother.Reset();

	UQuartzSubsystem* Quartz = UQuartzSubsystem::Get(World);
	if (!Quartz)
	{
		UE_LOG(LogBIRhythm, Warning, TEXT("Quartz is unavailable in this world."));
		return;
	}

	// 오디오 장치가 없는 환경에서는 Quartz 자체 클럭 매니저가 사용된다.
	const FName ClockName(*FString::Printf(TEXT("BIRhythm_%s"), *FGuid::NewGuid().ToString()));
	QuartzClock = Quartz->CreateNewClock(World, ClockName, FQuartzClockSettings());
	if (!QuartzClock)
	{
		UE_LOG(LogBIRhythm, Warning, TEXT("Could not create the Quartz clock."));
		return;
	}

	UQuartzClockHandle* ClockHandle = QuartzClock;
	FQuartzQuantizationBoundary TempoBoundary;
	ClockHandle->SetBeatsPerMinute(World, TempoBoundary, FOnQuartzCommandEventBP(), ClockHandle,
		BeatsPerMinute);

	if (BackgroundMusic.IsNull())
	{
		ClockHandle->StartClock(World, ClockHandle);
		bBeatClockRunning = true;
		return;
	}

	USoundBase* Sound = BackgroundMusic.LoadSynchronous();
	if (!Sound)
	{
		UE_LOG(LogBIRhythm, Warning, TEXT("Could not load the configured BGM: %s"), *BackgroundMusic.ToString());
		StopBeatClock();
		return;
	}

	MusicComponent = UGameplayStatics::CreateSound2D(World, Sound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (!MusicComponent)
	{
		UE_LOG(LogBIRhythm, Warning, TEXT("Could not create the BGM audio component."));
		StopBeatClock();
		return;
	}

	// 새 클럭의 첫 오디오 프레임에 BGM을 시작해 두 시간축의 원점을 맞춘다.
	FQuartzQuantizationBoundary PlayBoundary;
	PlayBoundary.Quantization = EQuartzCommandQuantization::Bar;
	PlayBoundary.bFireOnClockStart = true;
	PlayBoundary.bResumeClockOnQueued = true;
	FOnQuartzCommandEventBP PlaybackEvent;
	PlaybackEvent.BindDynamic(this, &UBIRhythmSubsystem::HandleMusicStarted);
	MusicComponent->OnAudioFinished.AddDynamic(this, &UBIRhythmSubsystem::HandleMusicFinished);
	MusicComponent->PlayQuantized(World, ClockHandle, PlayBoundary, PlaybackEvent);
}

void UBIRhythmSubsystem::StopBeatClock()
{
	const bool bWasRunning = bBeatClockRunning;
	bBeatClockRunning = false;
	ScheduledBeats.Reset();

	if (MusicComponent)
	{
		MusicComponent->OnAudioFinished.RemoveDynamic(this, &UBIRhythmSubsystem::HandleMusicFinished);
		MusicComponent->Stop();
		MusicComponent->DestroyComponent();
		MusicComponent = nullptr;
	}

	if (QuartzClock)
	{
		UQuartzClockHandle* ClockHandle = QuartzClock;
		QuartzClock = nullptr;
		if (UQuartzSubsystem* Quartz = UQuartzSubsystem::Get(GetWorld()))
		{
			Quartz->DeleteClockByHandle(GetWorld(), ClockHandle);
		}
	}

	if (bWasRunning)
	{
		OnBeatClockStopped.Broadcast();
	}
}

void UBIRhythmSubsystem::SetBeatClockPaused(bool bPaused)
{
	if (!bBeatClockRunning || !QuartzClock)
	{
		return;
	}

	UQuartzClockHandle* ClockHandle = QuartzClock;
	if (bPaused)
	{
		QuartzClock->PauseClock(GetWorld(), ClockHandle);
	}
	else
	{
		QuartzClock->ResumeClock(GetWorld(), ClockHandle);
	}
	if (MusicComponent)
	{
		MusicComponent->SetPaused(bPaused);
	}
}

uint64 UBIRhythmSubsystem::ScheduleAtBeat(double TargetBeat, FBIBeatCallback Callback)
{
	if (!bBeatClockRunning || !FMath::IsFinite(TargetBeat) || TargetBeat < 0.0 || !Callback.IsBound())
	{
		return 0;
	}

	const uint64 Handle = NextScheduledBeatHandle++;
	ScheduledBeats.Add(Handle, {TargetBeat, MoveTemp(Callback)});
	return Handle;
}

void UBIRhythmSubsystem::CancelScheduledBeat(uint64 Handle)
{
	ScheduledBeats.Remove(Handle);
}

void UBIRhythmSubsystem::DispatchScheduledBeats(double CurrentBeat)
{
	TArray<uint64, TInlineAllocator<8>> DueHandles;
	for (const TPair<uint64, FScheduledBeat>& Entry : ScheduledBeats)
	{
		if (Entry.Value.TargetBeat <= CurrentBeat)
		{
			DueHandles.Add(Entry.Key);
		}
	}
	DueHandles.Sort([this](uint64 Left, uint64 Right)
	{
		const double LeftBeat = ScheduledBeats.FindChecked(Left).TargetBeat;
		const double RightBeat = ScheduledBeats.FindChecked(Right).TargetBeat;
		return LeftBeat == RightBeat ? Left < Right : LeftBeat < RightBeat;
	});

	for (const uint64 Handle : DueHandles)
	{
		// 콜백이 다른 예약을 취소하거나 클럭을 멈출 수 있으므로 호출 직전에 꺼낸다.
		if (FScheduledBeat* Entry = ScheduledBeats.Find(Handle))
		{
			FBIBeatCallback Callback = MoveTemp(Entry->Callback);
			ScheduledBeats.Remove(Handle);
			Callback.ExecuteIfBound(CurrentBeat);
		}
	}
}

void UBIRhythmSubsystem::Deinitialize()
{
	StopBeatClock();
	Super::Deinitialize();
}

void UBIRhythmSubsystem::HandleMusicStarted(EQuartzCommandDelegateSubType EventType, FName /*EventName*/)
{
	if (!QuartzClock)
	{
		return;
	}

	if (EventType == EQuartzCommandDelegateSubType::CommandOnStarted)
	{
		bBeatClockRunning = true;
	}
	else if (EventType == EQuartzCommandDelegateSubType::CommandOnFailedToQueue
		|| EventType == EQuartzCommandDelegateSubType::CommandOnCanceled)
	{
		UE_LOG(LogBIRhythm, Warning, TEXT("Quartz BGM playback did not start."));
		StopBeatClock();
	}
}

void UBIRhythmSubsystem::HandleMusicFinished()
{
	StopBeatClock();
}

double UBIRhythmSubsystem::GetCurrentBeat() const
{
	return CVarBISmoothClock.GetValueOnAnyThread() ? GetSmoothBeat() : GetRawBeat();
}

double UBIRhythmSubsystem::GetRawBeat() const
{
	if (!bBeatClockRunning || !QuartzClock)
	{
		return -1.0;
	}

	const double Elapsed = QuartzClock->GetEstimatedRunTime(GetWorld());
	return Elapsed / GetSecondsPerBeat();
}

double UBIRhythmSubsystem::GetSmoothBeat() const
{
	if (!bBeatClockRunning || !QuartzClock)
	{
		return -1.0;
	}

	// Quartz는 오디오 묶음(약 21ms)마다 한꺼번에 갱신된다. 실제 시각으로 고르게 이어, 박을 지난 것을 그 프레임에 바로 안다.
	const double Elapsed = Smoother.Smooth(QuartzClock->GetEstimatedRunTime(GetWorld()), FPlatformTime::Seconds());
	return Elapsed / GetSecondsPerBeat();
}

void UBIRhythmSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const UQuartzClockHandle* ClockAtTickStart = QuartzClock.Get();
	// 다듬기는 매 틱 갱신해 둔다(꺼 둔 비교 측정에서도 GetSmoothBeat를 기준값으로 쓸 수 있게).
	GetSmoothBeat();
	const double CurrentBeat = GetCurrentBeat();
	if (CurrentBeat < 0.0)
	{
		return;
	}

	const int64 BeatIndex = FMath::FloorToInt64(CurrentBeat);
	if (BeatIndex > LastBroadcastBeat)
	{
		LastBroadcastBeat = BeatIndex;
		OnBeat.Broadcast(BeatIndex);
	}

	if (bBeatClockRunning && QuartzClock.Get() == ClockAtTickStart)
	{
		OnBeatUpdated.Broadcast(CurrentBeat);
		DispatchScheduledBeats(CurrentBeat);
	}
}

TStatId UBIRhythmSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBIRhythmSubsystem, STATGROUP_Tickables);
}
