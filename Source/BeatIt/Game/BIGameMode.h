#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BIGameMode.generated.h"

/**
 * 보스전 "심판": 경기를 시작하고, 승패를 판정하고, 재도전·타이틀 이동을 처리한다.
 * 결과는 ABIGameState에 기록한다. 타이틀·결과 화면 표시는 ABIPlayerController 담당.
 * 타이틀은 아레나 레벨 위에 덮는 UI다. 시작 버튼(StartMatch)을 누를 때까지 박자 클록과 보스는 멈춰 있다.
 */
UCLASS()
class BEATIT_API ABIGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABIGameMode();

	/**
	 * 캐릭터가 죽었을 때 호출. 플레이어가 조종하던 폰이면 패배, 아니면(보스) 승리.
	 * 이미 경기가 끝났으면 무시한다(동시 사망 등으로 결과가 뒤집히지 않게).
	 */
	UFUNCTION(BlueprintCallable, Category = "BI|Match")
	void ReportDeath(APawn* DeadPawn);

	/** 박자 클록을 켜고 OnMatchStarted를 알린다. 타이틀의 시작 버튼, 또는 재도전 레벨이 열릴 때 호출. */
	void StartMatch();

	/** 경기가 끝났을 때만 레벨을 통째로 다시 불러온다. */
	void RestartMatch();

	/** 같은 레벨을 다시 열어 타이틀을 띄운다(결과 화면·일시정지 메뉴). */
	void ReturnToTitle();

	/** 테스트용 콘솔 명령: `BIDebugEndFight 1` = 승리, `0` = 패배 */
	UFUNCTION(Exec)
	void BIDebugEndFight(bool bPlayerWon);

protected:
	/** 재도전이면 바로 시작하고, 아니면 타이틀을 띄우고 기다린다. */
	virtual void StartPlay() override;

private:
	void EndMatch(bool bPlayerWon);
	bool IsMatchOver() const;
};
