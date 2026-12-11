#include "GAS/BIAttributeSet.h"

#include "GameplayEffectExtension.h"
#include "GAS/BIGameplayTags.h"
#include "GAS/Abilities/BIBlockAbility.h"

bool UBIAttributeSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	if (IsIncomingDamage(Data))
	{
		// GE에는 음수(-피해량)로 들어 있다. 계산은 양수로 하고 다시 음수로 넣는다.
		float Damage = -Data.EvaluatedData.Magnitude;
		ModifyIncomingDamage(Data, Damage);
		Data.EvaluatedData.Magnitude = -Damage;
	}
	return true; // 줄이기만 하고 취소하지는 않는다(완전히 막아도 0으로 적용).
}

#pragma region Incoming Damage
bool UBIAttributeSet::IsIncomingDamage(const FGameplayEffectModCallbackData& Data) const
{
	return Data.EvaluatedData.Attribute == GetHealthAttribute()
		&& Data.EvaluatedData.ModifierOp == EGameplayModOp::Additive
		&& Data.EvaluatedData.Magnitude < 0.f;
}

void UBIAttributeSet::ModifyIncomingDamage(const FGameplayEffectModCallbackData& Data, float& InOutDamage) const
{
	ApplyBlock(Data, InOutDamage);
}

void UBIAttributeSet::ApplyBlock(const FGameplayEffectModCallbackData& Data, float& InOutDamage) const
{
	if (!Data.Target.HasMatchingGameplayTag(BITags::State_Blocking)
		|| Data.EffectSpec.GetDynamicAssetTags().HasTagExact(BITags::Effect_Damage_Unblockable))
	{
		return;
	}
	if (UBIBlockAbility* Block = FindActiveBlockAbility(Data.Target))
	{
		// 막지 못하면(뒤·옆, 가드 브레이크) InOutDamage는 그대로 남는다.
		Block->TryBlock(Data.EffectSpec.GetContext().GetEffectCauser(), InOutDamage);
	}
}

UBIBlockAbility* UBIAttributeSet::FindActiveBlockAbility(const UAbilitySystemComponent& ASC)
{
	for (const FGameplayAbilitySpec& Spec : ASC.GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}
		for (UGameplayAbility* Instance : Spec.GetAbilityInstances())
		{
			if (UBIBlockAbility* Block = Cast<UBIBlockAbility>(Instance))
			{
				return Block;
			}
		}
	}
	return nullptr;
}
#pragma endregion

// 값은 두 겹이다: BaseValue(영구 값, Instant GE가 바꿈)와
// CurrentValue(Base + 지속 효과 보정). 둘 다 범위를 넘지 않게 막는다.
void UBIAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBIAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBIAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
}
