#pragma once

#include "CoreMinimal.h"
#include "Character/BICharacterBase.h"
#include "BIBoss.generated.h"

/**
 * 보스(AI 캐릭터). 지금은 허수아비: 맞기만 하고, 자기 체력을 플레이어 HUD에 연결한다.
 * 레벨에 배치하면 엔진 기본값(AutoPossessAI = PlacedInWorld, AAIController)으로 빙의되어
 * ABICharacterBase::PossessedBy → GAS 초기화가 플레이어와 똑같이 일어난다.
 */
UCLASS()
class BEATIT_API ABIBoss : public ABICharacterBase
{
	GENERATED_BODY()

#pragma region Lifecycle
protected:
	virtual void BeginPlay() override;
#pragma endregion

#pragma region UI
private:
	/** 로컬 플레이어의 HUD 보스 체력바에 자기를 연결한다. */
	void ConnectHealthToHUD();
#pragma endregion
};
