#include "Player/BIPlayerController.h"

#include "AbilitySystemComponent.h"
#include "Boss/BIBossCharacter.h"
#include "Character/BICharacterBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GAS/Abilities/BIBossAttackAbility.h"
#include "TimerManager.h"
#include "EnhancedInputComponent.h"
#include "Game/BIGameState.h"
#include "GAS/BIGameplayTags.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UI/BIHUDWidget.h"
#include "UI/BIPauseWidget.h"
#include "UI/BIResultWidget.h"
#include "Title/BITitleWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIUI, Log, All);

void ABIPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// 이전 판의 결과 화면에서 UI 모드로 바꿔 둔 입력을 게임 모드로 되돌린다.
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);

	if (!IsLocalController())
	{
		return; // 화면이 없는 컨트롤러(서버 쪽 원격 플레이어)는 UI를 띄우지 않는다.
	}

	if (ABIGameState* State = GetWorld()->GetGameState<ABIGameState>())
	{
		State->OnMatchStarted.AddDynamic(this, &ABIPlayerController::HideTitle);
		State->OnMatchEnded.AddDynamic(this, &ABIPlayerController::ShowResult);
	}
	else
	{
		UE_LOG(LogBIUI, Warning, TEXT("ABIGameState가 없어 결과 화면을 띄울 수 없음"));
	}
}

void ABIPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (UBIHUDWidget* HUD = GetOrCreateHUD())
	{
		HUD->SetPlayer(Cast<ABICharacterBase>(InPawn));
	}
}

void ABIPlayerController::OnUnPossess()
{
	SetDebugInvulnerabilityTarget(nullptr);
	Super::OnUnPossess();
}

void ABIPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// 매핑(ESC → IA_Pause)은 폰이 등록하는 IMC_BeatIt에 있다.
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (Input && PauseAction)
	{
		Input->BindAction(PauseAction, ETriggerEvent::Started, this, &ABIPlayerController::OpenPauseMenu);
	}
}

void ABIPlayerController::OpenPauseMenu()
{
	if (PauseWidget || IsPaused())
	{
		return;
	}
	if (!PauseWidgetClass)
	{
		UE_LOG(LogBIUI, Warning, TEXT("PauseWidgetClass가 비어 있음 (BP_BIPlayerController에서 지정)"));
		return;
	}

	SetPause(true);
	if (UBIRhythmSubsystem* Rhythm = GetWorld()->GetSubsystem<UBIRhythmSubsystem>())
	{
		Rhythm->SetBeatClockPaused(true);
	}

	// HUD 위, 결과 화면·타이틀 아래.
	PauseWidget = CreateWidget<UBIPauseWidget>(this, PauseWidgetClass);
	PauseWidget->AddToViewport(/*ZOrder=*/15);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(PauseWidget->TakeWidget());
	SetInputMode(InputMode);
	SetShowMouseCursor(true);
}

void ABIPlayerController::ClosePauseMenu()
{
	if (!PauseWidget)
	{
		return;
	}
	PauseWidget->RemoveFromParent();
	PauseWidget = nullptr;

	if (UBIRhythmSubsystem* Rhythm = GetWorld()->GetSubsystem<UBIRhythmSubsystem>())
	{
		Rhythm->SetBeatClockPaused(false);
	}
	SetPause(false);

	// UI 모드는 키를 뗀 입력을 게임에 전달하지 않는다. 메뉴를 열 때 누르고 있던 이동 키가 계속 눌린 것으로 남지 않게 비운다.
	FlushPressedKeys();
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void ABIPlayerController::BIDebugInvulnerable(bool bEnabled)
{
#if !UE_BUILD_SHIPPING
	if (!IsLocalController() || !HasAuthority())
	{
		return;
	}

	UAbilitySystemComponent* ASC = nullptr;
	if (bEnabled)
	{
		const ABICharacterBase* PlayerCharacter = Cast<ABICharacterBase>(GetPawn());
		ASC = PlayerCharacter ? PlayerCharacter->GetAbilitySystemComponent() : nullptr;
		if (!ASC)
		{
			ClientMessage(TEXT("BI debug invulnerability requires a possessed player character."));
			return;
		}
	}

	SetDebugInvulnerabilityTarget(ASC);
	const TCHAR* Status = bEnabled ? TEXT("ON") : TEXT("OFF");
	UE_LOG(LogBIUI, Log, TEXT("BI debug invulnerability: %s"), Status);
	ClientMessage(FString::Printf(TEXT("BI debug invulnerability: %s"), Status));
#endif
}

void ABIPlayerController::BIDebugRollTest(float IntervalSeconds)
{
#if !UE_BUILD_SHIPPING
	GetWorldTimerManager().ClearTimer(DebugRollTestTimer);
	if (UAbilitySystemComponent* BossASC = RollTestBossASC.Get())
	{
		BossASC->OnAbilityEnded.Remove(RollTestAbilityEndedHandle);
	}
	RollTestBossASC.Reset();
	RollTestAbilityEndedHandle.Reset();
	if (IntervalSeconds > 0.f)
	{
		// 보스가 아직 준비되지 않았을 수 있으니, 찾을 때까지 IntervalSeconds마다 연결을 시도한다.
		GetWorldTimerManager().SetTimer(DebugRollTestTimer, this, &ABIPlayerController::BindRollTestToBoss, IntervalSeconds, true);
		BindRollTestToBoss();
	}
	ClientMessage(FString::Printf(TEXT("BI debug roll test: %.2f s"), IntervalSeconds));
#endif
}

void ABIPlayerController::BindRollTestToBoss()
{
#if !UE_BUILD_SHIPPING
	if (RollTestBossASC.IsValid())
	{
		GetWorldTimerManager().ClearTimer(DebugRollTestTimer);
		return;
	}
	for (TActorIterator<ABIBossCharacter> It(GetWorld()); It; ++It)
	{
		if (UAbilitySystemComponent* BossASC = It->GetAbilitySystemComponent())
		{
			// 보스의 공격이 끝나는 바로 그 순간에 옮긴다. 다음 공격을 고르기 전이라, 보스가 다가와 구르기를 고를 수 있다.
			RollTestBossASC = BossASC;
			RollTestAbilityEndedHandle = BossASC->OnAbilityEnded.AddUObject(this, &ABIPlayerController::HandleBossAbilityEndedForRollTest);
			GetWorldTimerManager().ClearTimer(DebugRollTestTimer);
			UE_LOG(LogBIUI, Log, TEXT("BI debug roll test bound to %s"), *It->GetName());
			return;
		}
	}
#endif
}

void ABIPlayerController::HandleBossAbilityEndedForRollTest(const FAbilityEndedData& Data)
{
#if !UE_BUILD_SHIPPING
	if (Data.AbilityThatEnded && Data.AbilityThatEnded->IsA<UBIBossAttackAbility>())
	{
		MoveAwayForRollTest();
	}
#endif
}

void ABIPlayerController::MoveAwayForRollTest()
{
#if !UE_BUILD_SHIPPING
	APawn* PlayerPawn = GetPawn();
	const UAbilitySystemComponent* BossASC = RollTestBossASC.Get();
	const AActor* Boss = BossASC ? BossASC->GetAvatarActor() : nullptr;
	if (!PlayerPawn || !Boss)
	{
		return;
	}
	// 보스와 플레이어 사이에 벽이 끼지 않는 방향을 고른다. 플레이어 쪽 방향부터 45도씩 돌려 보고,
	// 보스에서 그 자리까지 정적 지형(벽)에 막히지 않는 첫 방향을 쓴다(벽 너머로 옮기면 돌진이 벽에 막힌다).
	constexpr double MoveDistance = 600.0;
	FVector Away = PlayerPawn->GetActorLocation() - Boss->GetActorLocation();
	Away.Z = 0.0;
	if (!Away.Normalize())
	{
		Away = Boss->GetActorForwardVector().GetSafeNormal2D();
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BIRollTestMove), false, Boss);
	Params.AddIgnoredActor(PlayerPawn);
	// 캡슐 여유(약 1m)까지 비어 있어야 도착한 뒤 벽에 붙지 않는다.
	const double ClearDistance = MoveDistance + 100.0;
	bool bFound = false;
	FVector NewLocation = FVector::ZeroVector;
	for (int32 Step = 0; Step < 8 && !bFound; ++Step)
	{
		const FVector Direction = Away.RotateAngleAxis(45.0 * Step, FVector::UpVector);
		const FVector From = Boss->GetActorLocation();
		FHitResult WallHit;
		if (!GetWorld()->LineTraceSingleByChannel(WallHit, From, From + Direction * ClearDistance, ECC_WorldStatic, Params))
		{
			NewLocation = From + Direction * MoveDistance;
			bFound = true;
		}
	}
	if (!bFound)
	{
		UE_LOG(LogBIUI, Warning, TEXT("BI debug roll test found no open direction around the boss"));
		return;
	}
	NewLocation.Z = PlayerPawn->GetActorLocation().Z;
	PlayerPawn->SetActorLocation(NewLocation, false, nullptr, ETeleportType::TeleportPhysics);
	UE_LOG(LogBIUI, Log, TEXT("BI debug roll test moved player to %s"), *NewLocation.ToCompactString());
#endif
}

void ABIPlayerController::SetDebugInvulnerabilityTarget(UAbilitySystemComponent* ASC)
{
	UAbilitySystemComponent* PreviousASC = DebugInvulnerabilityTarget.Get();
	if (PreviousASC == ASC)
	{
		return;
	}

	if (PreviousASC)
	{
		PreviousASC->RemoveLooseGameplayTag(BITags::State_Invulnerable);
	}
	DebugInvulnerabilityTarget = ASC;
	if (ASC)
	{
		ASC->AddLooseGameplayTag(BITags::State_Invulnerable);
	}
}

void ABIPlayerController::ShowBossHealth(ABICharacterBase* Boss)
{
	if (UBIHUDWidget* HUD = GetOrCreateHUD())
	{
		HUD->SetBoss(Boss);
	}
}

UBIHUDWidget* ABIPlayerController::GetOrCreateHUD()
{
	if (HUDWidget || !IsLocalController())
	{
		return HUDWidget;
	}
	if (!HUDWidgetClass)
	{
		UE_LOG(LogBIUI, Warning, TEXT("HUDWidgetClass가 비어 있음 (BP_BIPlayerController에서 지정)"));
		return nullptr;
	}
	HUDWidget = CreateWidget<UBIHUDWidget>(this, HUDWidgetClass);
	HUDWidget->AddToViewport();
	return HUDWidget;
}

void ABIPlayerController::ShowTitle()
{
	if (!IsLocalController() || TitleWidget)
	{
		return;
	}
	if (!TitleWidgetClass)
	{
		UE_LOG(LogBIUI, Warning, TEXT("TitleWidgetClass가 비어 있음 (BP_BIPlayerController에서 지정)"));
		return;
	}

	// HUD와 결과 화면보다 위에 덮는다.
	TitleWidget = CreateWidget<UBITitleWidget>(this, TitleWidgetClass);
	TitleWidget->AddToViewport(/*ZOrder=*/20);
	TitleWidget->FocusStartButton(*this);
}

void ABIPlayerController::HideTitle()
{
	if (!TitleWidget)
	{
		return;
	}
	TitleWidget->RemoveFromParent();
	TitleWidget = nullptr;
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void ABIPlayerController::ShowResult(bool bPlayerWon)
{
	if (!ResultWidgetClass)
	{
		UE_LOG(LogBIUI, Warning, TEXT("ResultWidgetClass가 비어 있음 (BP_BIPlayerController에서 지정)"));
		return;
	}

	// 한 판에 한 번만 호출된다(GameState가 중복 방송을 막고, 재도전 시 레벨째 다시 만들어짐).
	// HUD 위에 덮이도록 더 높은 ZOrder로 띄운다.
	UBIResultWidget* ResultWidget = CreateWidget<UBIResultWidget>(this, ResultWidgetClass);
	ResultWidget->SetResult(bPlayerWon);
	ResultWidget->AddToViewport(/*ZOrder=*/10);

	// 버튼을 누를 수 있게: 입력은 UI로만, 마우스 커서 표시.
	SetInputMode(FInputModeUIOnly());
	SetShowMouseCursor(true);
}
