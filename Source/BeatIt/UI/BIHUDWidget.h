#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AttributeSet.h"
#include "BIHUDWidget.generated.h"

class ABICharacterBase;
class UAbilitySystemComponent;
class UProgressBar;
class UTextBlock;
struct FOnAttributeChangeData;

/**
 * 전투 HUD: 플레이어(좌하단) 체력·스태미나, 보스(상단) 체력.
 * 대상 ASC의 수치 변화를 구독해 값이 바뀔 때만 갱신한다.
 * 배치·디자인은 이 클래스를 부모로 한 WBP_HUD에서 한다(BindWidget 이름 일치 필수).
 */
UCLASS(Abstract)
class BEATIT_API UBIHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 플레이어 체력·스태미나 바에 연결한다(PlayerController가 빙의 시 호출). */
	void SetPlayer(ABICharacterBase* Player);

	/** 보스 체력바에 연결한다(보스가 BeginPlay에서 호출). */
	void SetBoss(ABICharacterBase* Boss);

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> PlayerHealthBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PlayerHealthText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> PlayerStaminaBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> BossHealthBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BossHealthText;

private:
	/**
	 * Target의 Value·Max 수치 변화를 구독하고 지금 값으로 한 번 그린다.
	 * Text는 없어도 된다(바만 있는 스태미나).
	 */
	void BindAttributeBar(ABICharacterBase* Target, const FGameplayAttribute& ValueAttribute,
		const FGameplayAttribute& MaxAttribute, UProgressBar* Bar, UTextBlock* Text);

	/** 델리게이트 콜백. Data 뒤의 인자들은 구독할 때 함께 묶어 둔 값(페이로드). */
	void HandleAttributeChanged(const FOnAttributeChangeData& Data, UAbilitySystemComponent* ASC,
		FGameplayAttribute ValueAttribute, FGameplayAttribute MaxAttribute, UProgressBar* Bar, UTextBlock* Text);

	/** ASC의 현재 Value/Max로 바(와 숫자)를 갱신한다. */
	void Refresh(const UAbilitySystemComponent* ASC, const FGameplayAttribute& ValueAttribute,
		const FGameplayAttribute& MaxAttribute, UProgressBar* Bar, UTextBlock* Text);
};
