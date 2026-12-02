#include "UI/BIHUDWidget.h"

#include "AbilitySystemComponent.h"
#include "Character/BICharacterBase.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "GAS/BIAttributeSet.h"

void UBIHUDWidget::SetPlayer(ABICharacterBase* Player)
{
	BindAttributeBar(Player, UBIAttributeSet::GetHealthAttribute(), UBIAttributeSet::GetMaxHealthAttribute(),
		PlayerHealthBar, PlayerHealthText);
	BindAttributeBar(Player, UBIAttributeSet::GetStaminaAttribute(), UBIAttributeSet::GetMaxStaminaAttribute(),
		PlayerStaminaBar, nullptr);
}

void UBIHUDWidget::SetBoss(ABICharacterBase* Boss)
{
	BindAttributeBar(Boss, UBIAttributeSet::GetHealthAttribute(), UBIAttributeSet::GetMaxHealthAttribute(),
		BossHealthBar, BossHealthText);
}

void UBIHUDWidget::BindAttributeBar(ABICharacterBase* Target, const FGameplayAttribute& ValueAttribute,
	const FGameplayAttribute& MaxAttribute, UProgressBar* Bar, UTextBlock* Text)
{
	UAbilitySystemComponent* ASC = Target ? Target->GetAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		return;
	}

	// 사망 판정·스태미나 회복과 같은 델리게이트를 UI도 구독한다. 구독자는 여럿이어도 된다.
	// 초기화 GE가 아직 안 들어갔어도, 들어가는 순간 이 콜백이 불려 바가 채워진다.
	for (const FGameplayAttribute& Attribute : { ValueAttribute, MaxAttribute })
	{
		ASC->GetGameplayAttributeValueChangeDelegate(Attribute)
			.AddUObject(this, &UBIHUDWidget::HandleAttributeChanged, ASC, ValueAttribute, MaxAttribute, Bar, Text);
	}
	Refresh(ASC, ValueAttribute, MaxAttribute, Bar, Text);
}

void UBIHUDWidget::HandleAttributeChanged(const FOnAttributeChangeData& Data, UAbilitySystemComponent* ASC,
	FGameplayAttribute ValueAttribute, FGameplayAttribute MaxAttribute, UProgressBar* Bar, UTextBlock* Text)
{
	Refresh(ASC, ValueAttribute, MaxAttribute, Bar, Text);
}

void UBIHUDWidget::Refresh(const UAbilitySystemComponent* ASC, const FGameplayAttribute& ValueAttribute,
	const FGameplayAttribute& MaxAttribute, UProgressBar* Bar, UTextBlock* Text)
{
	const float Value = ASC->GetNumericAttribute(ValueAttribute);
	const float MaxValue = ASC->GetNumericAttribute(MaxAttribute);

	Bar->SetPercent(MaxValue > 0.f ? Value / MaxValue : 0.f);
	if (Text)
	{
		Text->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Value, MaxValue)));
	}
}
