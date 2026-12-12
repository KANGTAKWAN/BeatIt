#pragma once

#include "Animation/AnimInstance.h"
#include "BIBossAnimInstance.generated.h"

struct FAnimNode_BlendSpacePlayer;

UCLASS()
class BEATIT_API UBIBossAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUninitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
	FAnimNode_BlendSpacePlayer* LocomotionPlayer = nullptr;
	void ResetGait();

	TOptional<float> OriginalAnimationRate;
	double GaitBeat = -1.0;
	float PreviousPhase = 0.f;
	float PreviousAnimationDelta = 0.f;
	float MeasuredCycleRate = 0.f;
};
