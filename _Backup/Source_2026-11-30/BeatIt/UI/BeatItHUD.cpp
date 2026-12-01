#include "UI/BeatItHUD.h"

#include "BeatItGameMode.h"
#include "Boss/BeatItBoss.h"
#include "Player/BeatItPlayerCharacter.h"
#include "GAS/BeatItAttributeSet.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"

void ABeatItHUD::DrawBar(float X, float Y, float Width, float Height, float Ratio, const FLinearColor& Color, const FString& Label)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X, Y, Width, Height);
	DrawRect(Color, X + 2.f, Y + 2.f, (Width - 4.f) * FMath::Clamp(Ratio, 0.f, 1.f), Height - 4.f);
	DrawText(Label, FLinearColor::White, X + 6.f, Y + 2.f, GEngine->GetSmallFont());
}

void ABeatItHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;

	if (const ABeatItPlayerCharacter* Player = Cast<ABeatItPlayerCharacter>(GetOwningPawn()))
	{
		if (const UBeatItAttributeSet* A = Player->GetAttributes())
		{
			DrawBar(40.f, H - 90.f, 360.f, 22.f, A->GetHealth() / FMath::Max(1.f, A->GetMaxHealth()),
				FLinearColor(0.8f, 0.1f, 0.1f), FString::Printf(TEXT("HP %.0f"), A->GetHealth()));
			DrawBar(40.f, H - 62.f, 360.f, 16.f, A->GetStamina() / FMath::Max(1.f, A->GetMaxStamina()),
				FLinearColor(0.2f, 0.7f, 0.2f), FString::Printf(TEXT("ST %.0f"), A->GetStamina()));
		}
	}

	for (TActorIterator<ABeatItBoss> It(GetWorld()); It; ++It)
	{
		if (const UBeatItAttributeSet* A = It->GetAttributes())
		{
			const float BarW = W * 0.5f;
			const float X = (W - BarW) * 0.5f;
			DrawBar(X, 40.f, BarW, 22.f, A->GetHealth() / FMath::Max(1.f, A->GetMaxHealth()),
				FLinearColor(0.7f, 0.05f, 0.05f), FString::Printf(TEXT("BOSS %.0f"), A->GetHealth()));
			DrawBar(X, 66.f, BarW, 10.f, A->GetPoise() / FMath::Max(1.f, A->GetMaxPoise()),
				FLinearColor(0.9f, 0.75f, 0.2f), FString());
		}
		break;
	}

	DrawText(TEXT("Move WASD   Jab LMB   Spin Kick RMB   Dodge Space   Retry R"),
		FLinearColor(1.f, 1.f, 1.f, 0.7f), 40.f, H - 32.f, GEngine->GetSmallFont());

	if (const ABeatItGameMode* GameMode = GetWorld()->GetAuthGameMode<ABeatItGameMode>())
	{
		const EBeatItFightState State = GameMode->GetFightState();
		if (State != EBeatItFightState::Fighting)
		{
			const FString Text = State == EBeatItFightState::Won ? TEXT("VICTORY  -  R to retry") : TEXT("DEFEATED");
			float TW, TH;
			GetTextSize(Text, TW, TH, GEngine->GetLargeFont(), 2.f);
			DrawText(Text, FLinearColor::White, (W - TW) * 0.5f, H * 0.4f, GEngine->GetLargeFont(), 2.f);
		}
	}
}
