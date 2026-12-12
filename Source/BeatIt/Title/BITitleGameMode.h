#pragma once

#include "GameFramework/GameModeBase.h"
#include "BITitleGameMode.generated.h"

class UBITitleWidget;

UCLASS()
class ABITitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABITitleGameMode();

	UFUNCTION(BlueprintCallable, Category = "BI|Match")
	void StartMatch();

protected:
	virtual void StartPlay() override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "BI|UI")
	TSubclassOf<UBITitleWidget> TitleWidgetClass;
	bool bStartingMatch = false;
};
