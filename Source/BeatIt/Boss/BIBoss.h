#pragma once

#include "CoreMinimal.h"
#include "Character/BICharacterBase.h"
#include "BIBoss.generated.h"

/**
 * 보스(AI 캐릭터). 맞으면 체력이 줄고, 자기 체력을 플레이어 HUD에 연결한다.
 * 레벨에 배치하거나 스폰하면 ABIBossAIController(BP에서는 BP_BIBossAIController)가 빙의해
 * ABICharacterBase::PossessedBy → GAS 초기화가 플레이어와 똑같이 일어난다.
 * 이동은 컨트롤러의 StateTree가 시키고, 몸은 컨트롤러가 바라보는 방향(플레이어)으로 돈다.
 */
UCLASS()
class BEATIT_API ABIBoss : public ABICharacterBase
{
	GENERATED_BODY()

public:
	ABIBoss();

#pragma region Lifecycle
protected:
	virtual void BeginPlay() override;
#pragma endregion

#pragma region Movement
private:
	/** 플레이어를 정면으로 보며 쫓고, 도착할 때 서서히 멈추도록 이동 기본값을 정한다. */
	void ConfigureMovement();
#pragma endregion

#pragma region UI
private:
	/** 로컬 플레이어의 HUD 보스 체력바에 자기를 연결한다. */
	void ConnectHealthToHUD();
#pragma endregion
};
