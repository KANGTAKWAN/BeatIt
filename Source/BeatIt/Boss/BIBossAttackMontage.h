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

	/** 이 타격에 박자 자동 동기화를 쓰는가. 패턴 설정과 bi.Boss.AutoSyncToBeat(비교 측정용, 0이면 끔)를 함께 본다. */
	bool UsesAutoSync(const FBIBossPatternHit& Hit);

	FPlaybackSettings CalculatePlaybackSettings(const FBIBossPatternHit& Hit, const UAnimMontage* PreviousMontage,
		double SecondsUntilHit);
}
