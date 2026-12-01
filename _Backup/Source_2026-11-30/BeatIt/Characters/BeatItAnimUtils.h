#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UAnimSequenceBase;
class UAnimMontage;

namespace BeatItAnim
{
	/** 애니메이션 에셋 재생 설정. Montage면 그대로, Sequence면 DefaultSlot 동적 몽타주로 재생. */
	struct FPlayParams
	{
		float PlayRate = 1.f;
		float StartTime = 0.f;
		float BlendIn = 0.1f;
		float BlendOut = 0.2f;
		/** 끝 프레임에서 멈춘 채 유지(사망 등). */
		bool bHoldLastFrame = false;
	};

	BEATIT_API UAnimMontage* Play(ACharacter* Character, UAnimSequenceBase* Anim, const FPlayParams& Params);

	BEATIT_API void Stop(ACharacter* Character, float BlendOut = 0.2f);
}
