#include "UI/BIPauseWidget.h"

#include "Components/Button.h"
#include "Game/BIGameMode.h"
#include "Player/BIPlayerController.h"

void UBIPauseWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// ESC 키 입력을 받으려면 위젯이 포커스를 가질 수 있어야 한다.
	SetIsFocusable(true);
	ResumeButton->OnClicked.AddDynamic(this, &UBIPauseWidget::HandleResumeClicked);
	TitleButton->OnClicked.AddDynamic(this, &UBIPauseWidget::HandleTitleClicked);
}

FReply UBIPauseWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		HandleResumeClicked();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UBIPauseWidget::HandleResumeClicked()
{
	if (ABIPlayerController* Controller = GetOwningPlayer<ABIPlayerController>())
	{
		Controller->ClosePauseMenu();
	}
}

// 싱글 플레이 전제: GameMode가 로컬에 있으므로 직접 호출한다(결과 화면과 같다).
void UBIPauseWidget::HandleTitleClicked()
{
	if (ABIGameMode* GameMode = GetWorld()->GetAuthGameMode<ABIGameMode>())
	{
		GameMode->ReturnToTitle();
	}
}
