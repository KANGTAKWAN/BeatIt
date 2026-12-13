#include "Title/BITitleGameMode.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"
#include "Title/BIArenaPreloadSubsystem.h"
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

	if (!TitleWidgetClass)
	{
		UE_LOG(LogTemp, Error, TEXT("Set TitleWidgetClass on the title game mode."));
		return;
	}

	UBITitleWidget* Widget = CreateWidget<UBITitleWidget>(Controller, TitleWidgetClass);
	if (Widget && Widget->AddToPlayerScreen())
	{
		Widget->FocusStartButton(*Controller);
		GetGameInstance()->GetSubsystem<UBIArenaPreloadSubsystem>()->Preload();
	}
}
