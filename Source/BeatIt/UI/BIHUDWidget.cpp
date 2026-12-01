#include "UI/BIHUDWidget.h"

#include "AbilitySystemComponent.h"
#include "Character/BICharacterBase.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "GAS/BIAttributeSet.h"

void UBIHUDWidget::SetPlayer(ABICharacterBase* Player)
{
	BindHealth(Player, PlayerHealthBar, PlayerHealthText);
}

void UBIHUDWidget::SetBoss(ABICharacterBase* Boss)
{
	BindHealth(Boss, BossHealthBar, BossHealthText);
}

void UBIHUDWidget::BindHealth(ABICharacterBase* Target, UProgressBar* Bar, UTextBlock* Text)
{
	UAbilitySystemComponent* ASC = Target ? Target->GetAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		return;
	}

	// 사망 판정(ABICharacterBase)과 같은 델리게이트를 UI도 구독한다. 구독자는 여럿이어도 된다.
	// 초기화 GE가 아직 안 들어갔어도, 들어가는 순간 이 콜백이 불려 바가 채워진다.
	for (const FGameplayAttribute& Attribute : { UBIAttributeSet::GetHealthAttribute(), UBIAttributeSet::GetMaxHealthAttribute() })
	{
		ASC->GetGameplayAttributeValueChangeDelegate(Attribute)
			.AddUObject(this, &UBIHUDWidget::HandleHealthAttributeChanged, ASC, Bar, Text);
	}
	Refresh(ASC, Bar, Text);
}

void UBIHUDWidget::HandleHealthAttributeChanged(const FOnAttributeChangeData& Data,
	UAbilitySystemComponent* ASC, UProgressBar* Bar, UTextBlock* Text)
{
	Refresh(ASC, Bar, Text);
}

void UBIHUDWidget::Refresh(const UAbilitySystemComponent* ASC, UProgressBar* Bar, UTextBlock* Text)
{
	const float Health = ASC->GetNumericAttribute(UBIAttributeSet::GetHealthAttribute());
	const float MaxHealth = ASC->GetNumericAttribute(UBIAttributeSet::GetMaxHealthAttribute());

	Bar->SetPercent(MaxHealth > 0.f ? Health / MaxHealth : 0.f);
	Text->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Health, MaxHealth)));
}
