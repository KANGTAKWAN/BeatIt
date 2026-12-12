#pragma once

#include "Blueprint/UserWidget.h"
#include "BITitleWidget.generated.h"

class SButton;

UCLASS()
class UBITitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void FocusStartButton(APlayerController& Controller);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	FReply StartGame();

	TSharedPtr<SButton> StartButton;
};
