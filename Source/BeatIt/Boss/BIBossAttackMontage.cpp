#include "Boss/BIBossAttackMontage.h"

#include "Animation/AnimSequenceBase.h"
#include "Boss/BIBossAttackPattern.h"

BIBossAttackMontage::FPlaybackSettings BIBossAttackMontage::CalculatePlaybackSettings(
	const FBIBossPatternHit& Hit, const UAnimMontage* PreviousMontage, double SecondsUntilHit)
{
	FPlaybackSettings Settings;
	const UAnimSequenceBase& Sequence = *Hit.Sequence;
	Settings.PlayRate = Hit.PlayRate;
	if (Hit.bAutoSyncToBeat)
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
