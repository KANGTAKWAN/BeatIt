#pragma once

#include "CoreMinimal.h"
#include "BIHitReaction.generated.h"

UENUM(BlueprintType)
enum class EBIHitReaction : uint8
{
	None,
	Light,
	Medium,
	Heavy
};
