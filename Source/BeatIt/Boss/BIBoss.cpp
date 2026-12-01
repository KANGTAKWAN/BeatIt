#include "Boss/BIBoss.h"

#include "Engine/World.h"
#include "Player/BIPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBoss, Log, All);

#pragma region Lifecycle
void ABIBoss::BeginPlay()
{
	Super::BeginPlay();
	ConnectHealthToHUD();
}
#pragma endregion

#pragma region UI
void ABIBoss::ConnectHealthToHUD()
{
	// 레벨이 BeginPlay를 시작할 때 플레이어 컨트롤러는 이미 로그인해 있다(싱글 플레이).
	if (ABIPlayerController* PC = Cast<ABIPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->ShowBossHealth(this);
	}
	else
	{
		UE_LOG(LogBIBoss, Warning, TEXT("ABIPlayerController가 없어 보스 체력바를 연결하지 못함"));
	}
}
#pragma endregion
