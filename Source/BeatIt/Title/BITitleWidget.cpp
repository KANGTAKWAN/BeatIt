#include "Title/BITitleWidget.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

#include "Title/BITitleGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Components/Button.h"
#include "Kismet/KismetSystemLibrary.h"

void UBITitleWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	StartButton->OnClicked.AddDynamic(this, &UBITitleWidget::StartGame);
	QuitButton->OnClicked.AddDynamic(this, &UBITitleWidget::QuitGame);
}

void UBITitleWidget::FocusStartButton(APlayerController& Controller)
{
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(StartButton->TakeWidget());
	Controller.SetInputMode(InputMode);
	Controller.SetShowMouseCursor(true);
}

void UBITitleWidget::StartGame()
{
	if (ABITitleGameMode* GameMode = GetWorld()->GetAuthGameMode<ABITitleGameMode>())
	{
		GameMode->StartMatch();
	}
}

void UBITitleWidget::QuitGame()
{
#if WITH_EDITOR
	// Let the editor tear down its own viewport after Slate finishes the click.
	if (GetWorld() && GetWorld()->WorldType == EWorldType::PIE && GEditor)
	{
		GEditor->RequestEndPlayMap();
		return;
	}
#endif

	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
