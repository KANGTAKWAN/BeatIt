#pragma once

#include "CoreMinimal.h"
#include "BIBossPreparationFinsTiming.generated.h"

/** The four cue positions use 1-based beats within each 4/4 bar. */
USTRUCT()
struct FBIBossPreparationFinsTiming
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", ClampMax = "4.99"))
	float FirstOpenBeat = 1.f;

	UPROPERTY(EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", ClampMax = "4.99"))
	float SecondOpenBeat = 3.f;

	UPROPERTY(EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", ClampMax = "4.99"))
	float SpreadBeat = 3.5f;

	UPROPERTY(EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", ClampMax = "4.99"))
	float CloseBeat = 4.f;

	UPROPERTY(EditAnywhere, Category = "Timing", meta = (ClampMin = "0.05"))
	float CloseDurationBeats = 1.f;
};
