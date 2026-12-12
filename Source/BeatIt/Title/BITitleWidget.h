#pragma once

#include "Blueprint/UserWidget.h"
#include "BITitleWidget.generated.h"

class UButton;

UCLASS(Abstract)
class UBITitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void FocusStartButton(APlayerController& Controller);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> StartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuitButton;

	UFUNCTION()
	void StartGame();

	UFUNCTION()
	void QuitGame();
};
