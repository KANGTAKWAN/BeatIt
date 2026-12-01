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

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

private:
	/** Health를 0 ~ MaxHealth로 제한한다. */
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UPROPERTY(VisibleAnywhere, Category = "BI|Attributes")
	FGameplayAttributeData Health;

	UPROPERTY(VisibleAnywhere, Category = "BI|Attributes")
	FGameplayAttributeData MaxHealth;
};
