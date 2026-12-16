#pragma once

#include "Animation/AnimMontage.h"

struct FBIBossPatternHit;

namespace BIBossAttackMontage
{
	struct FPlaybackSettings
	{
		FMontageBlendSettings BlendIn;
		FMontageBlendSettings BlendOut;
		float PlayRate = 1.f;
		float StartTime = 0.f;
	};

	FPlaybackSettings CalculatePlaybackSettings(const FBIBossPatternHit& Hit, const UAnimMontage* PreviousMontage,
		double SecondsUntilHit);
}
