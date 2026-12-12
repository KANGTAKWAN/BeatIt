#pragma once

#include "Animation/AnimMontage.h"

class UAnimSequenceBase;

namespace BIBossAttackMontage
{
	struct FPlaybackSettings
	{
		FMontageBlendSettings BlendIn;
		FMontageBlendSettings BlendOut;
		float PlayRate = 1.f;
		float StartTime = 0.f;
	};

	FPlaybackSettings CalculatePlaybackSettings(const UAnimSequenceBase& Sequence, const UAnimMontage* PreviousMontage,
		float ContactTime, double SecondsUntilHit);
}
