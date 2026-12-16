#pragma once

#include "GameplayEffectTypes.h"

class ABIBossCharacter;
class APawn;
class UAbilitySystemComponent;
class UGameplayAbility;
class UGameplayEffect;
struct FBIBossPatternHit;

namespace BIBossAttackHit
{
	struct FAppliedDamage
	{
		UAbilitySystemComponent* TargetASC = nullptr;
		FGameplayEffectSpecHandle Spec;
	};

	FAppliedDamage Apply(const UGameplayAbility& Ability, const ABIBossCharacter& Boss, APawn& Target,
		const FBIBossPatternHit& Hit, TSubclassOf<UGameplayEffect> DamageEffect, bool bMovementContact);
}
