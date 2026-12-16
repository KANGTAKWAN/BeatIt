#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BIPauseWidget.generated.h"

class UButton;

/**
 * 일시정지 메뉴(계속하기·타이틀로 버튼)의 로직. 열기·닫기는 ABIPlayerController가 한다.
 * 배치·디자인은 이 클래스를 부모로 한 WBP_Pause에서 한다.
 * BindWidget: WBP 안에 아래 변수와 "같은 이름"의 위젯이 있어야 컴파일된다.
 */
UCLASS(Abstract)
class BEATIT_API UBIPauseWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

	/** 메뉴가 열린 동안 ESC를 한 번 더 누르면 계속하기. */
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> TitleButton;

private:
	UFUNCTION()
	void HandleResumeClicked();

	UFUNCTION()
	void HandleTitleClicked();
};
