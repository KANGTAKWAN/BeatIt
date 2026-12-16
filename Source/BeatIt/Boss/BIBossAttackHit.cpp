#include "Boss/BIBossAttackHit.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbility.h"
#include "Boss/BIBossAttackPattern.h"
#include "Boss/BIBossCharacter.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GAS/Abilities/BIBossAttackAbility.h"
#include "GAS/BIAttributeSet.h"
#include "GAS/BIGameplayTags.h"

namespace
{
	bool IsTargetInHitRange(const ABIBossCharacter& Boss, const FBIBossPatternHit& Hit, const APawn& Target)
	{
		const FQuat Rotation = Boss.GetActorQuat();
		const FVector Center = Boss.GetActorLocation() + Rotation.GetForwardVector() * Hit.ForwardOffset;
		TArray<FOverlapResult> Overlaps;
		Boss.GetWorld()->OverlapMultiByObjectType(Overlaps, Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeBox(Hit.BoxExtent), FCollisionQueryParams(SCENE_QUERY_STAT(BIBossHitRange), false, &Boss));
		return Overlaps.ContainsByPredicate([&Target](const FOverlapResult& Overlap) { return Overlap.GetActor() == &Target; });
	}
}

BIBossAttackHit::FAppliedDamage BIBossAttackHit::Apply(const UGameplayAbility& Ability, const ABIBossCharacter& Boss,
	APawn& Target, const FBIBossPatternHit& Hit, TSubclassOf<UGameplayEffect> DamageEffect, bool bMovementContact)
{
	UAbilitySystemComponent* SourceASC = Ability.GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Target);
	if (!SourceASC || !TargetASC)
	{
		return {};
	}

	if (!bMovementContact && !IsTargetInHitRange(Boss, Hit, Target))
	{
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss attack missed %s: local offset %s"),
			*Target.GetName(), *Boss.GetActorQuat().UnrotateVector(Target.GetActorLocation() - Boss.GetActorLocation()).ToCompactString());
		return {};
	}

	const FGameplayEffectSpecHandle Spec = Ability.MakeOutgoingGameplayEffectSpec(
		DamageEffect, Ability.GetAbilityLevel());
	if (Spec.IsValid())
	{
		const FGameplayAttribute Health = UBIAttributeSet::GetHealthAttribute();
		const float HealthBeforeHit = TargetASC->GetNumericAttribute(Health);
		Spec.Data->SetSetByCallerMagnitude(BITags::Data_Damage, -Hit.Damage);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
		const float HealthAfterHit = TargetASC->GetNumericAttribute(Health);
		UE_LOG(LogBIBossAttack, Verbose, TEXT("Boss attack hit %s: health %.1f -> %.1f"),
			*Target.GetName(), HealthBeforeHit, HealthAfterHit);
		if (HealthAfterHit >= HealthBeforeHit)
		{
			return {};
		}

		// 직접 타격만 공격과 콤보를 끊는다. 구르기의 후속 화상 피해는 제외한다.
		const FGameplayTagContainer AttackTags(BITags::Ability_Attack);
		TargetASC->CancelAbilities(&AttackTags);

		if (HealthAfterHit > 0.f)
		{
			return {TargetASC, Spec};
		}
	}
	return {};
}
