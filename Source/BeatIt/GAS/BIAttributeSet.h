#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BIAttributeSet.generated.h"

/**
 * 캐릭터 수치. 값 변경은 GameplayEffect를 통해 ASC가 한다.
 * 초기값은 초기화 GE(GE_BIPlayerInit)가 넣는다.
 */
UCLASS()
class BEATIT_API UBIAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	// GetHealthAttribute() / GetHealth() / SetHealth() / InitHealth() 생성
	ATTRIBUTE_ACCESSORS_BASIC(UBIAttributeSet, Health)
	ATTRIBUTE_ACCESSORS_BASIC(UBIAttributeSet, MaxHealth)
	ATTRIBUTE_ACCESSORS_BASIC(UBIAttributeSet, Stamina)
	ATTRIBUTE_ACCESSORS_BASIC(UBIAttributeSet, MaxStamina)

	/** GE가 값을 바꾸기 직전. 들어오는 피해(Health 감소)면 ModifyIncomingDamage로 계산한 양으로 바꿔 적용한다. */
	virtual bool PreGameplayEffectExecute(struct FGameplayEffectModCallbackData& Data) override;

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

private:
#pragma region Incoming Damage
	/** 이 수정이 들어오는 피해인가: Health에 음수를 더하는 수정(GE_Damage). 회복·다른 어트리뷰트는 아니다. */
	bool IsIncomingDamage(const struct FGameplayEffectModCallbackData& Data) const;

	/** 받는 쪽에서 피해량(양수)을 계산한다. 단계를 늘릴 때(방어력·저항 등) 여기에 순서대로 추가한다. */
	void ModifyIncomingDamage(const struct FGameplayEffectModCallbackData& Data, float& InOutDamage) const;

	/** 막기 자세면 실행 중인 막기 Ability에 판정을 맡긴다(정면·스태미나·감소율은 UBIBlockAbility::TryBlock). */
	void ApplyBlock(const struct FGameplayEffectModCallbackData& Data, float& InOutDamage) const;

	/** ASC에서 지금 실행 중인 막기 Ability 인스턴스. 없으면 nullptr. */
	static class UBIBlockAbility* FindActiveBlockAbility(const UAbilitySystemComponent& ASC);
#pragma endregion

	/** Health를 0 ~ MaxHealth, Stamina를 0 ~ MaxStamina로 제한한다. */
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UPROPERTY(VisibleAnywhere, Category = "BI|Attributes")
	FGameplayAttributeData Health;

	UPROPERTY(VisibleAnywhere, Category = "BI|Attributes")
	FGameplayAttributeData MaxHealth;

	/** 공격 비용(Cost GE)으로 줄고, 회복 GE(GE_StaminaRegen)로 찬다. 지금은 플레이어만 쓴다. */
	UPROPERTY(VisibleAnywhere, Category = "BI|Attributes")
	FGameplayAttributeData Stamina;

	UPROPERTY(VisibleAnywhere, Category = "BI|Attributes")
	FGameplayAttributeData MaxStamina;
};
