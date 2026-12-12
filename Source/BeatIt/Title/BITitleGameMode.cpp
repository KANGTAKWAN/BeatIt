#include "Title/BITitleGameMode.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Title/BITitleWidget.h"

ABITitleGameMode::ABITitleGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

void ABITitleGameMode::StartMatch()
{
	if (!bStartingMatch)
	{
		bStartingMatch = true;
		UGameplayStatics::OpenLevel(this, TEXT("/Game/BeatIt/Maps/Lvl_BeatItArena"));
	}
}

void ABITitleGameMode::StartPlay()
{
	Super::StartPlay();

	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (!Controller || !Controller->IsLocalController())
	{
		return;
	}

	TitleWidget = CreateWidget<UBITitleWidget>(Controller);
	if (TitleWidget && TitleWidget->AddToPlayerScreen())
	{
		TitleWidget->FocusStartButton(*Controller);
	}
}
