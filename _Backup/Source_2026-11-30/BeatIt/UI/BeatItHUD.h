#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BeatItHUD.generated.h"

/** 임시 HUD(캔버스): 플레이어 체력·스태미나, 보스 체력·자세, 조작 안내, 승패. */
UCLASS()
class BEATIT_API ABeatItHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float Width, float Height, float Ratio, const FLinearColor& Color, const FString& Label);
};
