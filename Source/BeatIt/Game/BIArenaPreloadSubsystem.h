#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "BIArenaPreloadSubsystem.generated.h"

struct FStreamableHandle;

// 타이틀 월드가 정리되는 동안에도 아레나 에셋을 유지한다.
UCLASS()
class UBIArenaPreloadSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void Preload();
	void Release();

private:
	TSharedPtr<FStreamableHandle> Handle;
};
