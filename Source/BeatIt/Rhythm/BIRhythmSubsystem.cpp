#include "Rhythm/BIRhythmSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Guid.h"
#include "Quartz/AudioMixerClockHandle.h"
#include "Quartz/QuartzSubsystem.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIRhythm, Log, All);

void UBIRhythmSubsystem::StartBeatClock()
{
	StopBeatClock();

	UWorld* World = GetWorld();
	LastBroadcastBeat = -1;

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
	FOnQuartzCommandEventBP PlaybackEvent;
	PlaybackEvent.BindDynamic(this, &UBIRhythmSubsystem::HandleMusicStarted);
	MusicComponent->OnAudioFinished.AddDynamic(this, &UBIRhythmSubsystem::HandleMusicFinished);
	MusicComponent->PlayQuantized(World, ClockHandle, PlayBoundary, PlaybackEvent);
	ClockHandle->StartClock(World, ClockHandle);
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
#if !UE_BUILD_SHIPPING
		if (GEngine)
		{
			GEngine->RemoveOnScreenDebugMessage(GetUniqueID());
		}
#endif
		OnBeatClockStopped.Broadcast();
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
	if (!bBeatClockRunning || !QuartzClock)
	{
		return -1.0;
	}

	const double Elapsed = QuartzClock->GetEstimatedRunTime(GetWorld());
	return Elapsed / GetSecondsPerBeat();
}

void UBIRhythmSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const UQuartzClockHandle* ClockAtTickStart = QuartzClock.Get();
	const double CurrentBeat = GetCurrentBeat();
	if (CurrentBeat < 0.0)
	{
		return;
	}

	const int64 BeatIndex = FMath::FloorToInt64(CurrentBeat);
	if (BeatIndex > LastBroadcastBeat)
	{
		LastBroadcastBeat = BeatIndex;
		UE_LOG(LogBIRhythm, Verbose, TEXT("Beat %lld"), BeatIndex);
#if !UE_BUILD_SHIPPING
		if (GEngine && GetWorld()->GetNetMode() != NM_DedicatedServer)
		{
			GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 1.f, FColor::Cyan,
				FString::Printf(TEXT("Beat %lld  |  %.0f BPM"), BeatIndex, BeatsPerMinute));
		}
#endif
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
