#include "Boss/BIBossAttackMontage.h"

#include "Animation/AnimSequenceBase.h"
#include "Boss/BIBossAttackPattern.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<bool> CVarBIBossAutoSyncToBeat(
		TEXT("bi.Boss.AutoSyncToBeat"),
		true,
		TEXT("0: 비교 측정용. 보스 공격 모션을 박자에 맞추지 않고 처음부터 1배속으로 재생한다."));
}

bool BIBossAttackMontage::UsesAutoSync(const FBIBossPatternHit& Hit)
{
	return Hit.bAutoSyncToBeat && CVarBIBossAutoSyncToBeat.GetValueOnGameThread();
}

BIBossAttackMontage::FPlaybackSettings BIBossAttackMontage::CalculatePlaybackSettings(
	const FBIBossPatternHit& Hit, const UAnimMontage* PreviousMontage, double SecondsUntilHit)
{
	FPlaybackSettings Settings;
	const UAnimSequenceBase& Sequence = *Hit.Sequence;
	// 패턴에서 끈 타격은 정한 배속, 측정용으로 끈 타격은 원본 속도로 처음부터 재생한다.
	Settings.PlayRate = Hit.bAutoSyncToBeat ? 1.f : Hit.PlayRate;
	if (UsesAutoSync(Hit))
	{
		const float ContactTime = FMath::Clamp(Hit.ContactTime, 0.01f, Sequence.GetPlayLength());
		Settings.PlayRate = FMath::Min(Hit.MaxPlayRate, static_cast<float>(ContactTime / SecondsUntilHit));
		Settings.StartTime = FMath::Max(0.f, ContactTime - Settings.PlayRate * static_cast<float>(SecondsUntilHit));
	}

	float MaxBlendIn = 0.22f;
	if (PreviousMontage)
	{
		// Give a repeated swing more time to blend from recovery back into its windup.
		MaxBlendIn = PreviousMontage->GetFirstAnimReference() == &Sequence ? 0.34f : 0.24f;
	}
	Settings.BlendIn.Blend.BlendTime = FMath::Min(MaxBlendIn, static_cast<float>(SecondsUntilHit) * 0.8f);
	Settings.BlendIn.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
	Settings.BlendOut.Blend.BlendTime = 0.24f;
	Settings.BlendOut.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
	return Settings;
}
