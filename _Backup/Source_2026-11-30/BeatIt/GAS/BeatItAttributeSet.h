#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BeatItAttributeSet.generated.h"

/**
 * 체력·스태미나·자세. 싱글플레이 전용이라 복제하지 않는다.
 * 자세(Poise)는 틀만 둔다: 피격 시 깎이고 0이 되면 경직 — 규칙은 추후 결정.
 */
UCLASS()
class BEATIT_API UBeatItAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UBeatItAttributeSet();

	ATTRIBUTE_ACCESSORS_BASIC(UBeatItAttributeSet, Health);
	ATTRIBUTE_ACCESSORS_BASIC(UBeatItAttributeSet, MaxHealth);
	ATTRIBUTE_ACCESSORS_BASIC(UBeatItAttributeSet, Stamina);
	ATTRIBUTE_ACCESSORS_BASIC(UBeatItAttributeSet, MaxStamina);
	ATTRIBUTE_ACCESSORS_BASIC(UBeatItAttributeSet, Poise);
	ATTRIBUTE_ACCESSORS_BASIC(UBeatItAttributeSet, MaxPoise);

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "Health")
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, Category = "Health")
	FGameplayAttributeData MaxHealth;

	UPROPERTY(BlueprintReadOnly, Category = "Stamina")
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, Category = "Stamina")
	FGameplayAttributeData MaxStamina;

	UPROPERTY(BlueprintReadOnly, Category = "Poise")
	FGameplayAttributeData Poise;

	UPROPERTY(BlueprintReadOnly, Category = "Poise")
	FGameplayAttributeData MaxPoise;
};
