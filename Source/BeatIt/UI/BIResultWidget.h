#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BIResultWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * 결과 화면(승리/패배 + 재도전·타이틀로 버튼)의 로직.
 * 배치·디자인은 이 클래스를 부모로 한 WBP_Result에서 한다.
 * BindWidget: WBP 안에 아래 변수와 "같은 이름"의 위젯이 있어야 컴파일된다.
 */
UCLASS(Abstract)
class BEATIT_API UBIResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetResult(bool bPlayerWon);

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ResultText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RetryButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> TitleButton;

	UPROPERTY(EditDefaultsOnly, Category = "BI|UI")
	FText WinText = NSLOCTEXT("BI", "ResultWin", "승리!");

	UPROPERTY(EditDefaultsOnly, Category = "BI|UI")
	FText LoseText = NSLOCTEXT("BI", "ResultLose", "패배...");

private:
	UFUNCTION()
	void HandleRetryClicked();

	UFUNCTION()
	void HandleTitleClicked();
};
