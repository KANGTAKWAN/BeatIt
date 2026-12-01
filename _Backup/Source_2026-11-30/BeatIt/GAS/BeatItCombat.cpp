#include "GAS/BeatItCombat.h"

#include "GAS/BeatItAttributeSet.h"
#include "GAS/BeatItGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace BeatItCombat
{
	const FName HealthDamageName(TEXT("Damage.Health"));
	const FName PoiseDamageName(TEXT("Damage.Poise"));

	static TAutoConsoleVariable<bool> CVarShowHitboxes(
		TEXT("BeatIt.ShowHitboxes"), false,
		TEXT("공격 판정 구와 보스 예고 범위를 그린다."));

	bool ShouldDrawHitboxes() { return CVarShowHitboxes.GetValueOnGameThread(); }
}

UGE_BeatItDamage::UGE_BeatItDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	auto AddDamageModifier = [this](const FGameplayAttribute& Attribute, FName DataName)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataName = DataName;

		FGameplayModifierInfo& Mod = Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = Attribute;
		Mod.ModifierOp = EGameplayModOp::Additive;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	};

	AddDamageModifier(UBeatItAttributeSet::GetHealthAttribute(), BeatItCombat::HealthDamageName);
	AddDamageModifier(UBeatItAttributeSet::GetPoiseAttribute(), BeatItCombat::PoiseDamageName);
}

void BeatItCombat::FindTargetsInSphere(const AActor* Instigator, const FVector& Center, float Radius,
	TArray<UAbilitySystemComponent*>& OutTargets)
{
	OutTargets.Reset();
	if (!Instigator || !Instigator->GetWorld())
	{
		return;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BeatItHit), false, Instigator);
	Instigator->GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Overlap.GetActor()))
		{
			OutTargets.AddUnique(ASC);
		}
	}
}

BeatItCombat::EHitResult BeatItCombat::ApplyHit(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target,
	float HealthDamage, float PoiseDamage, TSubclassOf<UGameplayEffect> EffectClass)
{
	if (!Source || !Target || Target->HasMatchingGameplayTag(BeatItTags::State_Dead))
	{
		return EHitResult::Ignored;
	}
	if (Target->HasMatchingGameplayTag(BeatItTags::State_Dodge_Invulnerable))
	{
		return EHitResult::Dodged;
	}

	if (!EffectClass)
	{
		EffectClass = UGE_BeatItDamage::StaticClass();
	}

	FGameplayEffectContextHandle Context = Source->MakeEffectContext();
	FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(EffectClass, 1.f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(HealthDamageName, -HealthDamage);
		Spec.Data->SetSetByCallerMagnitude(PoiseDamageName, -PoiseDamage);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target);
	}
	return EHitResult::Hit;
}
