#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "BIGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBIMatchStartedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBIMatchEndedSignature, bool, bPlayerWon);

/**
 * 경기 상황 "점수판". 값은 GameMode만 바꾸고, UI 등은 여기서 읽거나 이벤트를 구독한다.
 * 승패는 저장하지 않고 OnMatchEnded로 한 번 전달만 한다(지금 승패를 다시 읽는 곳이 없음).
 */
UCLASS()
class BEATIT_API ABIGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	/** 타이틀에서 시작 버튼을 눌렀는가(재도전이면 레벨이 열리자마자). */
	UFUNCTION(BlueprintPure, Category = "BI|Match")
	bool IsMatchStarted() const { return bMatchStarted; }

	UFUNCTION(BlueprintPure, Category = "BI|Match")
	bool IsMatchOver() const { return bMatchOver; }

	/** 경기가 시작되는 순간 한 번 호출. */
	UPROPERTY(BlueprintAssignable, Category = "BI|Match")
	FBIMatchStartedSignature OnMatchStarted;

	/** 경기가 끝나는 순간 한 번 호출. */
	UPROPERTY(BlueprintAssignable, Category = "BI|Match")
	FBIMatchEndedSignature OnMatchEnded;

private:
	friend class ABIGameMode;

	/** GameMode 전용. 이미 시작했으면 무시. */
	void StartMatch();

	/** GameMode 전용. 이미 끝났으면 무시. */
	void EndMatch(bool bPlayerWon);

	UPROPERTY(VisibleInstanceOnly, Category = "BI|Match")
	bool bMatchStarted = false;

	UPROPERTY(VisibleInstanceOnly, Category = "BI|Match")
	bool bMatchOver = false;
};
