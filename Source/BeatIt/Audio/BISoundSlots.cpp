#include "Audio/BISoundSlots.h"

#include "Sound/SoundBase.h"

USoundBase* UBISoundSlots::ResolveAnimationSound(EBIAnimationSound Slot) const
{
	switch (Slot)
	{
	case EBIAnimationSound::AttackSwing: return AttackSwing;
	case EBIAnimationSound::HeavyAttackSwing: return HeavyAttackSwing;
	case EBIAnimationSound::Damage: return Damage;
	case EBIAnimationSound::Dodge: return Dodge;
	case EBIAnimationSound::Footsteps: return Footsteps;
	case EBIAnimationSound::Jump: return Jump;
	case EBIAnimationSound::BossFootsteps: return BossFootsteps;
	default: return nullptr;
	}
}
