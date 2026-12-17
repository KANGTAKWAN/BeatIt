#include "Rhythm/BIClockSmoother.h"

double FBIClockSmoother::Smooth(double Clock, double Now)
{
	if (bHasClockOffset)
	{
		ClockOffset -= DecayPerSecond * FMath::Max(Now - ClockOffsetDecayTime, 0.0);
	}
	ClockOffsetDecayTime = Now;

	if (Clock != LastClockSeconds)
	{
		LastClockSeconds = Clock;
		LastClockRealSeconds = Now;
		const double Sample = Clock - Now;
		// 갱신을 늦게 볼수록 표본이 작아지므로 큰 쪽(갱신 바로 그때)을 따른다.
		// 표본이 크게 작아졌으면(오디오가 멈췄다 다시 감, 시계를 새로 시작) 새로 맞춘다.
		if (!bHasClockOffset || Sample > ClockOffset || Sample < ClockOffset - ResyncSeconds)
		{
			ClockOffset = Sample;
			bHasClockOffset = true;
		}
	}
	if (!bHasClockOffset)
	{
		return Clock;
	}
	// 시계가 멈췄으면(오디오 끊김) 마지막 갱신 뒤 StallSeconds에서 멈춘다(다시 갱신되면 이어 간다).
	return FMath::Min(Now, LastClockRealSeconds + StallSeconds) + ClockOffset;
}
