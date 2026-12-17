#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BIPlayerController.generated.h"

class ABICharacterBase;
class UAbilitySystemComponent;
class UBIHUDWidget;
class UBIPauseWidget;
class UBIResultWidget;
class UBITitleWidget;
class UInputAction;

/**
 * 화면 UI 담당: 타이틀, 전투 HUD(체력바), 일시정지 메뉴, 경기 종료 결과 화면.
 * (버튼 동작은 위젯이 GameMode를 직접 호출한다. 싱글 플레이 전제.)
 */
UCLASS()
class BEATIT_API ABIPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** 보스 체력바에 연결한다(보스가 BeginPlay에서 호출). */
	void ShowBossHealth(ABICharacterBase* Boss);

	/** 타이틀을 HUD 위에 덮고 입력을 UI로만 받는다. 경기가 시작되면(OnMatchStarted) 닫는다. */
	void ShowTitle();

	/** 일시정지 메뉴를 닫고 게임을 이어서 진행한다(UBIPauseWidget의 계속하기·ESC). */
	void ClosePauseMenu();

	/** 개발 빌드에서 현재 플레이어의 무적을 켜거나 끈다. */
	UFUNCTION(Exec)
	void BIDebugInvulnerable(bool bEnabled);

	/** 개발 빌드 측정용: 보스의 공격이 끝날 때마다 플레이어를 보스에게서 600cm 떨어뜨려 구르기 돌진을 유도한다. 0보다 크면 켜고(보스를 찾을 때까지 그 간격으로 다시 시도), 0이면 끈다. */
	UFUNCTION(Exec)
	void BIDebugRollTest(float IntervalSeconds);

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void SetupInputComponent() override;

	/** 경기 시작 전 띄울 타이틀(WBP_Title 지정). 불투명하게 아레나를 가린다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|UI")
	TSubclassOf<UBITitleWidget> TitleWidgetClass;

	/** 전투 중 띄울 HUD(WBP_HUD 지정). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|UI")
	TSubclassOf<UBIHUDWidget> HUDWidgetClass;

	/** 경기가 끝나면 띄울 결과 위젯(WBP_Result 지정). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|UI")
	TSubclassOf<UBIResultWidget> ResultWidgetClass;

	/** 전투 중 ESC로 띄울 일시정지 메뉴(WBP_Pause 지정). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|UI")
	TSubclassOf<UBIPauseWidget> PauseWidgetClass;

	/** 일시정지 메뉴를 여는 입력(IA_Pause, IMC_BeatIt에서 ESC에 매핑). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> PauseAction;

private:
	void SetDebugInvulnerabilityTarget(UAbilitySystemComponent* ASC);

	/** BIDebugRollTest: 보스의 ASC를 찾아 공격 종료에 연결한다. */
	void BindRollTestToBoss();
	void HandleBossAbilityEndedForRollTest(const struct FAbilityEndedData& Data);
	void MoveAwayForRollTest();
	FTimerHandle DebugRollTestTimer;
	TWeakObjectPtr<UAbilitySystemComponent> RollTestBossASC;
	FDelegateHandle RollTestAbilityEndedHandle;
	TWeakObjectPtr<UAbilitySystemComponent> DebugInvulnerabilityTarget;

	/** HUD를 처음 요청받을 때 만들어 화면에 붙인다. 빙의·보스 등록 중 먼저 오는 쪽이 만든다. */
	UBIHUDWidget* GetOrCreateHUD();

	/** GameState의 OnMatchStarted에 연결. 타이틀을 닫고 게임 입력으로 돌린다. */
	UFUNCTION()
	void HideTitle();

	/** GameState의 OnMatchEnded에 연결. 결과 화면을 바로 띄운다(뒤로 보스가 쓰러지고 플레이어가 춤춘다). */
	UFUNCTION()
	void ShowResult(bool bPlayerWon);

	/** PauseAction에 연결. 게임을 멈추고 메뉴를 띄운다. 타이틀·결과 화면에서는 입력이 UI로만 가서 불리지 않는다. */
	void OpenPauseMenu();

	UPROPERTY(Transient)
	TObjectPtr<UBITitleWidget> TitleWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBIHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBIPauseWidget> PauseWidget;
};
