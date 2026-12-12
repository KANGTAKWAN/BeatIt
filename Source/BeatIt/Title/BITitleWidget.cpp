#include "Title/BITitleWidget.h"

#include "Title/BITitleGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "BITitle"

TSharedRef<SWidget> UBITitleWidget::RebuildWidget()
{
	const FLinearColor Background(0.012f, 0.017f, 0.025f);
	const FLinearColor Foreground(0.94f, 0.94f, 0.90f);
	const FLinearColor Accent(1.0f, 0.25f, 0.09f);
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	TSharedRef<SHorizontalBox> BeatBars = SNew(SHorizontalBox);
	constexpr float BarHeights[] = { 48.f, 106.f, 174.f, 92.f, 238.f, 312.f, 192.f, 120.f, 52.f };
	for (const float Height : BarHeights)
	{
		BeatBars->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
		[
			SNew(SBox).WidthOverride(20.f).HeightOverride(Height)
			[
				SNew(SBorder).BorderImage(WhiteBrush)
				.BorderBackgroundColor(Accent * (0.22f + 0.78f * Height / 312.f))
			]
		];
	}

	return SNew(SBorder)
		.BorderImage(WhiteBrush)
		.BorderBackgroundColor(Background)
		.Padding(36.f)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			[
				SNew(SBox).WidthOverride(980.f).HeightOverride(500.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("GameTitle", "BEAT IT"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 116))
							.ColorAndOpacity(Foreground)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6.f, 20.f, 0.f, 0.f)
						[
							SAssignNew(StartButton, SButton)
							.OnClicked_UObject(this, &UBITitleWidget::StartGame)
							.ButtonColorAndOpacity(Accent)
							.ContentPadding(FMargin(44.f, 14.f))
							[
								SNew(STextBlock)
								.Text(LOCTEXT("Start", "START GAME"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 21))
								.ColorAndOpacity(Foreground)
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(52.f, 0.f, 24.f, 0.f)
					[
						BeatBars
					]
				]
			]
		];
}

void UBITitleWidget::FocusStartButton(APlayerController& Controller)
{
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(StartButton);
	Controller.SetInputMode(InputMode);
	Controller.SetShowMouseCursor(true);
}

void UBITitleWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	StartButton.Reset();
}

FReply UBITitleWidget::StartGame()
{
	if (ABITitleGameMode* GameMode = GetWorld()->GetAuthGameMode<ABITitleGameMode>())
	{
		GameMode->StartMatch();
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
