#include "Boss/BossPatternData.h"

float UBossPatternData::GetFirstHitOffset() const
{
	float Result = TNumericLimits<float>::Max();
	for (const FBossPatternHit& Hit : Hits)
	{
		Result = FMath::Min(Result, Hit.BeatOffset);
	}
	return Hits.Num() > 0 ? Result : 0.f;
}

float UBossPatternData::GetLastHitOffset() const
{
	float Result = 0.f;
	for (const FBossPatternHit& Hit : Hits)
	{
		Result = FMath::Max(Result, Hit.BeatOffset);
	}
	return Result;
}
