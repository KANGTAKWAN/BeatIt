#pragma once

#include "CoreMinimal.h"
#include "Rhythm/BIRhythmSubsystem.h"

class UBIBossAttackPattern;
struct FBIBossPatternHit;

struct FBIBossAttackBeat
{
	enum class EPhase : uint8 { Windup, Impact, Skipped, Finished };

	EPhase Phase = EPhase::Finished;
	const FBIBossPatternHit* Hit = nullptr;
	const FBIBossPatternHit* Followup = nullptr;
	double HitBeat = 0.0;
	double FollowupBeat = 0.0;
	int32 HitNumber = 0;
};

class FBIBossAttackTimeline
{
public:
	void Start(UBIRhythmSubsystem& InRhythm, UBIBossAttackPattern& InPattern, FSimpleDelegate OnClockStopped);
	void Stop();
	bool ScheduleNext(FBIBeatCallback Callback);
	FBIBossAttackBeat Advance(double CurrentBeat);
	UBIRhythmSubsystem* GetRhythm() const { return Rhythm.Get(); }

private:
	TWeakObjectPtr<UBIRhythmSubsystem> Rhythm;
	TWeakObjectPtr<UBIBossAttackPattern> Pattern;
	FDelegateHandle ClockStoppedHandle;
	uint64 ScheduledBeatHandle = 0;
	double StartBeat = 0.0;
	int32 NextHitIndex = 0;
	bool bWaitingForImpact = false;
};
