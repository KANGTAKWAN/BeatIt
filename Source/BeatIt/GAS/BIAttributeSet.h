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

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

private:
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
