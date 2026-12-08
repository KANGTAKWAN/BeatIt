#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BIGameMode.generated.h"

/**
 * 보스전 "심판": 승패를 판정하고 재도전·타이틀 이동을 처리한다.
 * 결과는 ABIGameState에 기록한다. 결과 화면 표시는 ABIPlayerController 담당.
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

	/** 경기가 끝났을 때만 레벨을 통째로 다시 불러온다. */
	void RestartMatch();

	/** 경기가 끝났을 때만 TitleLevel로 이동한다. */
	void ReturnToTitle();

	/** 테스트용 콘솔 명령: `BIDebugEndFight 1` = 승리, `0` = 패배 */
	UFUNCTION(Exec)
	void BIDebugEndFight(bool bPlayerWon);

protected:
	virtual void StartPlay() override;

	/** "타이틀로" 버튼이 이동할 맵. 비어 있으면 버튼이 아무것도 하지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Match")
	TSoftObjectPtr<UWorld> TitleLevel;

private:
	void EndMatch(bool bPlayerWon);
	bool IsMatchOver() const;
};
