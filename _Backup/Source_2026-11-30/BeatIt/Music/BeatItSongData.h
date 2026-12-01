#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BeatItSongData.generated.h"

class USoundBase;

/** 곡 하나의 박자 정보. 박 0 = 곡의 첫 다운비트. */
UCLASS(BlueprintType)
class BEATIT_API UBeatItSongData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Song")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Song", meta = (ClampMin = "1.0"))
	float BeatsPerMinute = 139.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Song", meta = (ClampMin = "1"))
	int32 BeatsPerBar = 4;

	/** 재생 시작부터 첫 다운비트(박 0)까지의 시간(초). 곡 앞 무음/인트로 보정용. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Song", meta = (ClampMin = "0.0"))
	float FirstBeatOffsetSeconds = 0.f;

	double GetSecondsPerBeat() const { return 60.0 / FMath::Max(1.0, (double)BeatsPerMinute); }
};
