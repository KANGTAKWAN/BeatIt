#include "Game/BIGameState.h"

void ABIGameState::StartMatch()
{
	if (bMatchStarted)
	{
		return;
	}

	bMatchStarted = true;
	OnMatchStarted.Broadcast();
}

void ABIGameState::EndMatch(bool bPlayerWon)
{
	if (bMatchOver)
	{
		return;
	}

	bMatchOver = true;
	OnMatchEnded.Broadcast(bPlayerWon);
}
