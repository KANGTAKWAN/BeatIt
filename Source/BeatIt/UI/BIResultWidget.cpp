#include "UI/BIResultWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Game/BIGameMode.h"

void UBIResultWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	RetryButton->OnClicked.AddDynamic(this, &UBIResultWidget::HandleRetryClicked);
	TitleButton->OnClicked.AddDynamic(this, &UBIResultWidget::HandleTitleClicked);
}

void UBIResultWidget::SetResult(bool bPlayerWon)
{
	ResultText->SetText(bPlayerWon ? WinText : LoseText);
}

// 싱글 플레이 전제: GameMode가 로컬에 있으므로 직접 호출한다.
// (멀티플레이라면 클라이언트에는 GameMode가 없어 PlayerController의 Server RPC를 거쳐야 한다.)
void UBIResultWidget::HandleRetryClicked()
{
	if (ABIGameMode* GameMode = GetWorld()->GetAuthGameMode<ABIGameMode>())
	{
		GameMode->RestartMatch();
	}
}

void UBIResultWidget::HandleTitleClicked()
{
	if (ABIGameMode* GameMode = GetWorld()->GetAuthGameMode<ABIGameMode>())
	{
		GameMode->ReturnToTitle();
	}
}
