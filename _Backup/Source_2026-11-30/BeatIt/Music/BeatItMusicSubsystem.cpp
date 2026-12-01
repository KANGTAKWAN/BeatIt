#include "Music/BeatItMusicSubsystem.h"

#include "Music/BeatItSongData.h"
#include "Quartz/QuartzSubsystem.h"
#include "Quartz/AudioMixerClockHandle.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogBeatItMusic);

static TAutoConsoleVariable<bool> CVarShowBeat(
	TEXT("BeatIt.ShowBeat"), false,
	TEXT("화면에 현재 박/마디를 표시한다."));

void UBeatItMusicSubsystem::Deinitialize()
{
	StopSong();
	Super::Deinitialize();
}

TStatId UBeatItMusicSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBeatItMusicSubsystem, STATGROUP_Tickables);
}

void UBeatItMusicSubsystem::EnsureClock()
{
	UWorld* World = GetWorld();
	UQuartzSubsystem* Quartz = UQuartzSubsystem::Get(World);
	if (!Quartz || !Song)
	{
		return;
	}

	// 시작할 때마다 새 클럭을 만든다: 재도전 직후 이전 클럭의 실행 시간이 남아 있는 문제를 피한다.
	const FName ClockName(*FString::Printf(TEXT("BeatItSongClock_%d"), ++ClockSerial));

	FQuartzClockSettings Settings;
	Settings.TimeSignature.NumBeats = Song->BeatsPerBar;
	Clock = Quartz->CreateNewClock(World, ClockName, Settings, /*bOverrideSettingsIfClockExists*/ true);

	if (Clock)
	{
		FQuartzQuantizationBoundary Immediate;
		UQuartzClockHandle* ClockRef = Clock;
		Clock->SetBeatsPerMinute(World, Immediate, FOnQuartzCommandEventBP(), ClockRef, Song->BeatsPerMinute);
	}
}

void UBeatItMusicSubsystem::StartSong(UBeatItSongData* InSong)
{
	StopSong();

	Song = InSong;
	if (!Song)
	{
		UE_LOG(LogBeatItMusic, Warning, TEXT("StartSong: 곡 데이터가 없습니다."));
		return;
	}

	EnsureClock();
	if (!Clock)
	{
		UE_LOG(LogBeatItMusic, Error, TEXT("StartSong: Quartz 클럭 생성 실패"));
		return;
	}

	UWorld* World = GetWorld();
	UQuartzClockHandle* ClockRef = Clock;
	if (Song->Sound)
	{
		MusicComponent = UGameplayStatics::CreateSound2D(World, Song->Sound, 1.f, 1.f, 0.f, nullptr, false, /*bAutoDestroy*/ false);
	}

	if (MusicComponent)
	{
		// 클럭 시작과 같은 오디오 프레임에 재생 → 클럭 실행 시간 = 곡 재생 시간
		FQuartzQuantizationBoundary OnClockStart;
		OnClockStart.Quantization = EQuartzCommandQuantization::Bar;
		OnClockStart.bFireOnClockStart = true;

		FOnQuartzCommandEventBP OnPlayEvent;
		OnPlayEvent.BindDynamic(this, &UBeatItMusicSubsystem::HandleQuantizedPlayEvent);
		MusicComponent->PlayQuantized(World, ClockRef, OnClockStart, OnPlayEvent);
		Clock->StartClock(World, ClockRef);
	}
	else
	{
		// 사운드 없이 클럭만 돌린다(무음 테스트: 예고 동작만 보고 피할 수 있는지 확인용).
		SongStartClockTime = 0.0;
		Clock->StartClock(World, ClockRef);
		bSongRunning = true;
		UE_LOG(LogBeatItMusic, Log, TEXT("클럭만 시작 (사운드 없음, BPM %.2f)"), Song->BeatsPerMinute);
	}
}

void UBeatItMusicSubsystem::RestartSong()
{
	StartSong(Song);
	OnSongRestarted.Broadcast();
}

void UBeatItMusicSubsystem::StopSong()
{
	CancelAllScheduled();
	SongStartClockTime = 0.0;
	bSongRunning = false;
	LastRawClockTime = -1.0;
	SmoothedSongTime = 0.0;

	if (MusicComponent)
	{
		MusicComponent->Stop();
		MusicComponent->DestroyComponent();
		MusicComponent = nullptr;
	}
	if (Clock)
	{
		UWorld* World = GetWorld();
		UQuartzClockHandle* ClockRef = Clock;
		Clock->StopClock(World, /*CancelPendingEvents*/ true, ClockRef);
		if (UQuartzSubsystem* Quartz = UQuartzSubsystem::Get(World))
		{
			Quartz->DeleteClockByHandle(World, ClockRef);
		}
		Clock = nullptr;
	}
}

void UBeatItMusicSubsystem::HandleQuantizedPlayEvent(EQuartzCommandDelegateSubType EventType, FName Name)
{
	if (EventType == EQuartzCommandDelegateSubType::CommandOnStarted)
	{
		// 재생은 마디 경계에서 시작된다(클럭 시작 직후가 아닐 수 있음).
		// 이벤트 도착 시 클럭 시간을 가장 가까운 마디 경계로 반올림해 곡 시작 시각으로 쓴다.
		const double BarSeconds = GetSecondsPerBeat() * (Song ? Song->BeatsPerBar : 4);
		const double ClockNow = Clock ? Clock->GetEstimatedRunTime(GetWorld()) : 0.0;
		SongStartClockTime = FMath::RoundToDouble(ClockNow / BarSeconds) * BarSeconds;

		bSongRunning = true;
		LastRawClockTime = -1.0;
		SmoothedSongTime = FMath::Max(0.0, ClockNow - SongStartClockTime);
		UE_LOG(LogBeatItMusic, Log, TEXT("곡 재생 시작 (BPM %.2f, 클럭 %.3fs → 곡 시작 기준 %.3fs)"),
			Song ? Song->BeatsPerMinute : 0.f, ClockNow, SongStartClockTime);
	}
	else if (EventType == EQuartzCommandDelegateSubType::CommandOnFailedToQueue)
	{
		UE_LOG(LogBeatItMusic, Error, TEXT("곡 PlayQuantized 실패"));
	}
}

void UBeatItMusicSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bSongRunning && Clock)
	{
		const double Raw = Clock->GetEstimatedRunTime(GetWorld()) - SongStartClockTime;
		SmoothedSongTime += DeltaTime;

		if (Raw != LastRawClockTime)
		{
			LastRawClockTime = Raw;
			const double Error = Raw - SmoothedSongTime;
			// 크게 어긋나면 즉시 맞추고, 작게 어긋나면 서서히 따라간다.
			SmoothedSongTime = FMath::Abs(Error) > 0.05 ? Raw : SmoothedSongTime + Error * 0.2;
		}

		FireDueEvents();
	}

	if (CVarShowBeat.GetValueOnGameThread())
	{
		DrawBeatDebug();
	}
}

double UBeatItMusicSubsystem::GetSecondsPerBeat() const
{
	return Song ? Song->GetSecondsPerBeat() : 0.5;
}

double UBeatItMusicSubsystem::SongTimeToBeat(double SongTime) const
{
	const double Offset = Song ? Song->FirstBeatOffsetSeconds : 0.0;
	return (SongTime - Offset) / GetSecondsPerBeat();
}

double UBeatItMusicSubsystem::BeatToSongTime(double Beat) const
{
	const double Offset = Song ? Song->FirstBeatOffsetSeconds : 0.0;
	return Offset + Beat * GetSecondsPerBeat();
}

double UBeatItMusicSubsystem::GetCurrentBeat() const
{
	return SongTimeToBeat(SmoothedSongTime);
}

int32 UBeatItMusicSubsystem::FindNextStartBeat(double FirstHitOffsetBeats, double MinTelegraphSeconds) const
{
	const double Now = GetCurrentBeat();
	const double MinFirstHitBeat = Now + MinTelegraphSeconds / GetSecondsPerBeat();
	// StartBeat + FirstHitOffset >= MinFirstHitBeat, StartBeat > Now
	const int32 ByTelegraph = FMath::CeilToInt32(MinFirstHitBeat - FirstHitOffsetBeats);
	const int32 ByNow = FMath::FloorToInt32(Now) + 1;
	return FMath::Max(ByTelegraph, ByNow);
}

FBeatEventHandle UBeatItMusicSubsystem::ScheduleAtBeat(double Beat, FOnBeatEvent Callback)
{
	FScheduledBeatEvent& Event = Scheduled.AddDefaulted_GetRef();
	Event.Handle = NextHandle++;
	Event.Beat = Beat;
	Event.Callback = MoveTemp(Callback);
	return Event.Handle;
}

void UBeatItMusicSubsystem::CancelScheduled(FBeatEventHandle Handle)
{
	if (Handle == 0)
	{
		return;
	}
	Scheduled.RemoveAll([Handle](const FScheduledBeatEvent& E) { return E.Handle == Handle; });

	// 이번 프레임에 실행 대기 중인 것도 취소(같은 프레임 경직 등)
	for (FScheduledBeatEvent& E : Dispatching)
	{
		if (E.Handle == Handle)
		{
			E.Callback.Unbind();
		}
	}
}

void UBeatItMusicSubsystem::CancelAllScheduled()
{
	Scheduled.Reset();
	for (FScheduledBeatEvent& E : Dispatching)
	{
		E.Callback.Unbind();
	}
}

void UBeatItMusicSubsystem::FireDueEvents()
{
	const double Now = GetCurrentBeat();

	// 콜백 안에서 예약/취소가 일어날 수 있으므로, 먼저 실행할 것만 떼어 낸다.
	Dispatching.Reset();
	for (int32 i = Scheduled.Num() - 1; i >= 0; --i)
	{
		if (Scheduled[i].Beat <= Now)
		{
			Dispatching.Add(MoveTemp(Scheduled[i]));
			Scheduled.RemoveAtSwap(i, EAllowShrinking::No);
		}
	}
	Dispatching.Sort([](const FScheduledBeatEvent& A, const FScheduledBeatEvent& B) { return A.Beat < B.Beat; });

	// 인덱스로 순회: 콜백이 CancelScheduled로 뒤쪽 항목을 Unbind할 수 있다.
	for (int32 i = 0; i < Dispatching.Num(); ++i)
	{
		FOnBeatEvent Callback = Dispatching[i].Callback;
		const double Beat = Dispatching[i].Beat;
		Callback.ExecuteIfBound(Beat, Now);
	}
	Dispatching.Reset();
}

void UBeatItMusicSubsystem::DrawBeatDebug() const
{
	if (!GEngine)
	{
		return;
	}
	const int32 BeatsPerBar = Song ? Song->BeatsPerBar : 4;
	const double Beat = GetCurrentBeat();
	const int32 Whole = FMath::FloorToInt32(Beat);
	const int32 Bar = Whole >= 0 ? Whole / BeatsPerBar : -1;
	const int32 InBar = Whole >= 0 ? (Whole % BeatsPerBar) + 1 : 0;
	const double Frac = Beat - Whole;

	GEngine->AddOnScreenDebugMessage(
		/*Key*/ 0x8EA7, 0.f, Frac < 0.15 ? FColor::Yellow : FColor::White,
		FString::Printf(TEXT("마디 %d  박 %d  (%.2f)  t=%.3fs  예약 %d"), Bar, InBar, Beat, SmoothedSongTime, Scheduled.Num()));
}
