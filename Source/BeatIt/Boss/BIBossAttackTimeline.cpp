#include "Boss/BIBossAttackTimeline.h"

#include "Boss/BIBossAttackPattern.h"

void FBIBossAttackTimeline::Start(UBIRhythmSubsystem& InRhythm, UBIBossAttackPattern& InPattern, FSimpleDelegate OnClockStopped)
{
	Stop();
	Rhythm = &InRhythm;
	Pattern = &InPattern;
	ClockStoppedHandle = InRhythm.OnBeatClockStopped.Add(MoveTemp(OnClockStopped));
	const FBIBossPatternHit& FirstHit = InPattern.Hits[0];
	StartBeat = FMath::FloorToDouble(InRhythm.GetCurrentBeat()) + 1.0
		+ FMath::Max(0.0, FirstHit.WindupBeats - FirstHit.BeatOffset);
}

void FBIBossAttackTimeline::Stop()
{
	if (UBIRhythmSubsystem* BeatClock = Rhythm.Get())
	{
		BeatClock->OnBeatClockStopped.Remove(ClockStoppedHandle);
		BeatClock->CancelScheduledBeat(ScheduledBeatHandle);
	}
	*this = FBIBossAttackTimeline();
}

bool FBIBossAttackTimeline::ScheduleNext(FBIBeatCallback Callback)
{
	UBIRhythmSubsystem* BeatClock = Rhythm.Get();
	const UBIBossAttackPattern* AttackPattern = Pattern.Get();
	if (!BeatClock || !AttackPattern)
	{
		return false;
	}

	double TargetBeat = StartBeat + AttackPattern->Hits.Last().BeatOffset + AttackPattern->RecoveryBeats;
	if (AttackPattern->Hits.IsValidIndex(NextHitIndex))
	{
		const FBIBossPatternHit& Hit = AttackPattern->Hits[NextHitIndex];
		TargetBeat = StartBeat + Hit.BeatOffset - (bWaitingForImpact ? 0.0 : Hit.WindupBeats);
	}
	ScheduledBeatHandle = BeatClock->ScheduleAtBeat(FMath::Max(0.0, TargetBeat), MoveTemp(Callback));
	return ScheduledBeatHandle != 0;
}

FBIBossAttackBeat FBIBossAttackTimeline::Advance(double CurrentBeat)
{
	ScheduledBeatHandle = 0;
	FBIBossAttackBeat Beat;
	const UBIBossAttackPattern* AttackPattern = Pattern.Get();
	if (!AttackPattern || !AttackPattern->Hits.IsValidIndex(NextHitIndex))
	{
		return Beat;
	}

	const TArray<FBIBossPatternHit>& Hits = AttackPattern->Hits;
	Beat.Hit = &Hits[NextHitIndex];
	Beat.HitBeat = StartBeat + Beat.Hit->BeatOffset;
	Beat.HitNumber = NextHitIndex + 1;
	if (bWaitingForImpact)
	{
		Beat.Phase = FBIBossAttackBeat::EPhase::Impact;
		++NextHitIndex;
		bWaitingForImpact = Hits.IsValidIndex(NextHitIndex) && Hits[NextHitIndex].bContinuePreviousAnimation;
		if (bWaitingForImpact)
		{
			Beat.Followup = &Hits[NextHitIndex];
			Beat.FollowupBeat = StartBeat + Beat.Followup->BeatOffset;
		}
	}
	else if (CurrentBeat < Beat.HitBeat)
	{
		Beat.Phase = FBIBossAttackBeat::EPhase::Windup;
		bWaitingForImpact = true;
	}
	else
	{
		Beat.Phase = FBIBossAttackBeat::EPhase::Skipped;
		++NextHitIndex;
	}
	return Beat;
}
