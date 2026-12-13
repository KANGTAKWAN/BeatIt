#include "Audio/BISoundSlots.h"

#include "Sound/SoundBase.h"

UBISoundSlots::UBISoundSlots()
{
	LightHits.SetNum(4);
	MediumHits.SetNum(2);
	Footsteps.SetNum(3);
}

namespace
{
	USoundBase* PickSound(const TArray<TObjectPtr<USoundBase>>& Sounds)
	{
		TArray<USoundBase*, TInlineAllocator<4>> Assigned;
		for (USoundBase* Sound : Sounds)
		{
			if (Sound)
			{
				Assigned.Add(Sound);
			}
		}
		return Assigned.IsEmpty() ? nullptr : Assigned[FMath::RandHelper(Assigned.Num())];
	}
}

USoundBase* UBISoundSlots::ResolveAnimationSound(EBIAnimationSound Slot) const
{
	switch (Slot)
	{
	case EBIAnimationSound::AttackSwing: return AttackSwing;
	case EBIAnimationSound::HeavyAttackSwing: return HeavyAttackSwing;
	case EBIAnimationSound::LightHits: return PickSound(LightHits);
	case EBIAnimationSound::MediumHits: return PickSound(MediumHits);
	case EBIAnimationSound::HeavyHit: return HeavyHit;
	case EBIAnimationSound::Dodge: return Dodge;
	case EBIAnimationSound::Footsteps: return PickSound(Footsteps);
	case EBIAnimationSound::Jump: return Jump;
	case EBIAnimationSound::Land: return Land;
	case EBIAnimationSound::IntroLand: return IntroLand;
	case EBIAnimationSound::FinsOpen: return FinsOpen;
	case EBIAnimationSound::FinsClose: return FinsClose;
	case EBIAnimationSound::IdleBreakRoar: return IdleBreakRoar;
	case EBIAnimationSound::Swing1: return Swing1;
	case EBIAnimationSound::Swing2: return Swing2;
	case EBIAnimationSound::Swing3: return Swing3;
	case EBIAnimationSound::SmashJump: return SmashJump;
	case EBIAnimationSound::RollIgnite: return RollIgnite;
	default: return nullptr;
	}
}
