#include "Boss/BIBoss.h"

#include "Boss/BIBossAIController.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/BIPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBoss, Log, All);

ABIBoss::ABIBoss()
{
	// 레벨에 배치한 보스든 스폰한 보스든 보스 전용 AI 컨트롤러가 빙의한다.
	AIControllerClass = ABIBossAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// 몸은 이동 방향이 아니라 컨트롤러 방향(= SetFocus한 플레이어)으로 돈다.
	// → 옆으로 돌아 들어오는 플레이어도 계속 정면으로 본다.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = true;
	Movement->RotationRate = FRotator(0.f, 360.f, 0.f);
	Movement->MaxWalkSpeed = 350.f; // 플레이어(기본 600)보다 느리게: 거리를 벌려 피할 수 있게
}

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
