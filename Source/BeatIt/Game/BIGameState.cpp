#include "Game/BIGameState.h"

void ABIGameState::EndMatch(bool bPlayerWon)
{
	if (bMatchOver)
	{
		return;
	}

	bMatchOver = true;
	OnMatchEnded.Broadcast(bPlayerWon);
}
