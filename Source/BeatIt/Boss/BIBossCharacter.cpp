#include "Boss/BIBossCharacter.h"

#include "AbilitySystemComponent.h"
#include "Boss/BIBossAIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/Abilities/BIBossAttackAbility.h"
#include "Player/BIPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBoss, Log, All);

ABIBossCharacter::ABIBossCharacter()
{
	// 레벨에 배치한 보스든 스폰한 보스든 보스 전용 AI 컨트롤러가 빙의한다.
	AIControllerClass = ABIBossAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	ConfigureMovement();

	AttackAbilityClasses = {UBIBossSwingAbility::StaticClass(), UBIBossSmashAbility::StaticClass(),
		UBIBossRollingChargeAbility::StaticClass()};
}

void ABIBossCharacter::InitAbilitySystem()
{
	Super::InitAbilitySystem();

	PreparedAttackHandle = FGameplayAbilitySpecHandle();
	for (const TSubclassOf<UBIBossAttackAbility>& AttackClass : AttackAbilityClasses)
	{
		if (AttackClass && !AttackClass->HasAnyClassFlags(CLASS_Abstract) && !AbilitySystem->FindAbilitySpecFromClass(AttackClass))
		{
			AbilitySystem->GiveAbility(FGameplayAbilitySpec(AttackClass));
		}
	}
}

FGameplayAbilitySpecHandle ABIBossCharacter::PrepareAttackAbility()
{
	const ABIBossAIController* AI = Cast<ABIBossAIController>(GetController());
	const APawn* Target = AI ? AI->TargetPlayer.Get() : nullptr;
	const double Distance = Target ? FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) : 0.0;
	constexpr double MinRollDistance = 400.0;
	constexpr double StationarySpeedCmPerSecond = 5.0;
	const bool bCanRoll = Target && Distance >= MinRollDistance
		&& Target->GetVelocity().SizeSquared2D() <= FMath::Square(StationarySpeedCmPerSecond);
	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<3>> Candidates;
	for (const TSubclassOf<UBIBossAttackAbility>& AttackClass : AttackAbilityClasses)
	{
		const FGameplayAbilitySpec* Spec = AttackClass ? AbilitySystem->FindAbilitySpecFromClass(AttackClass) : nullptr;
		const UBIBossAttackAbility* Attack = Spec ? Cast<UBIBossAttackAbility>(Spec->GetPrimaryInstance()) : nullptr;
		if (Attack && !Spec->IsActive() && Attack->HasValidAttackPattern())
		{
			if (Attack->IsA<UBIBossRollingChargeAbility>())
			{
				if (bCanRoll && Attack->IsInExtendedAttackRange(Distance))
				{
					PreparedAttackHandle = Spec->Handle;
					return PreparedAttackHandle;
				}
				continue;
			}
			Candidates.AddUnique(Spec->Handle);
		}
	}

	if (Candidates.Contains(PreparedAttackHandle))
	{
		return PreparedAttackHandle;
	}
	PreparedAttackHandle = FGameplayAbilitySpecHandle();
	if (!Candidates.IsEmpty())
	{
		PreparedAttackHandle = Candidates[FMath::RandHelper(Candidates.Num())];
	}
	return PreparedAttackHandle;
}

FGameplayAbilitySpecHandle ABIBossCharacter::TryActivatePreparedAttack()
{
	const FGameplayAbilitySpecHandle CheckedHandle = PreparedAttackHandle;
	const FGameplayAbilitySpecHandle Handle = PrepareAttackAbility();
	// If the target started moving, let chase check the replacement attack's range first.
	if (CheckedHandle.IsValid() && CheckedHandle != Handle)
	{
		return FGameplayAbilitySpecHandle();
	}
	PreparedAttackHandle = FGameplayAbilitySpecHandle();
	return Handle.IsValid() && AbilitySystem->TryActivateAbility(Handle) ? Handle : FGameplayAbilitySpecHandle();
}

#pragma region Movement
void ABIBossCharacter::ConfigureMovement()
{
	// 몸은 이동 방향이 아니라 컨트롤러 방향(= SetFocus한 플레이어)으로 돈다.
	// → 옆으로 돌아 들어오는 플레이어도 계속 정면으로 본다.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = true;
	Movement->RotationRate = FRotator(0.f, 360.f, 0.f);
	Movement->MaxWalkSpeed = 350.f; // 플레이어(기본 600)보다 느리게: 거리를 벌려 피할 수 있게

	// 도착할 때 속도가 한 프레임에 0이 되면 ABP의 Speed가 뚝 떨어져 걷기→아이들이 끊긴다.
	// 가속 기반 경로 이동: 목표 BrakingDistance 안에서 입력을 줄여 서서히 감속한다.
	FNavMovementProperties& NavProps = *Movement->GetNavMovementProperties();
	NavProps.bUseAccelerationForPaths = true;
	NavProps.bUseFixedBrakingDistanceForPaths = true;
	NavProps.FixedPathBrakingDistance = 400.f;
	// 도착 후 남은 속도는 마찰 없이 일정한 감속으로 줄인다(기본값은 마찰이 커서 바로 선다).
	Movement->bUseSeparateBrakingFriction = true;
	Movement->BrakingFriction = 0.f;
	Movement->BrakingDecelerationWalking = 600.f;
}
#pragma endregion

#pragma region Lifecycle
void ABIBossCharacter::BeginPlay()
{
	Super::BeginPlay();
	// 보스가 가까이 있어도 카메라 스프링 암이 접히지 않게 한다.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	ConnectHealthToHUD();
}
#pragma endregion

#pragma region UI
void ABIBossCharacter::ConnectHealthToHUD()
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
