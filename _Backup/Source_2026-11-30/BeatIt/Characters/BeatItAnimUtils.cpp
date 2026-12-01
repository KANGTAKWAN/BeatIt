#include "Characters/BeatItAnimUtils.h"

#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

static UAnimInstance* GetAnimInstance(ACharacter* Character)
{
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	return Mesh ? Mesh->GetAnimInstance() : nullptr;
}

UAnimMontage* BeatItAnim::Play(ACharacter* Character, UAnimSequenceBase* Anim, const FPlayParams& Params)
{
	UAnimInstance* AnimInstance = GetAnimInstance(Character);
	if (!AnimInstance || !Anim)
	{
		return nullptr;
	}

	const float Rate = FMath::Max(0.01f, Params.PlayRate);
	UAnimMontage* Montage = Cast<UAnimMontage>(Anim);
	if (Montage)
	{
		AnimInstance->Montage_Play(Montage, Rate, EMontagePlayReturnType::MontageLength, Params.StartTime);
	}
	else
	{
		Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"),
			Params.BlendIn, Params.BlendOut, Rate, 1, -1.f, Params.StartTime);
	}

	if (Montage && Params.bHoldLastFrame)
	{
		// 동적 몽타주는 매번 새로 만들어지므로 플래그를 바꿔도 에셋에는 영향 없음
		if (!Cast<UAnimMontage>(Anim))
		{
			Montage->bEnableAutoBlendOut = false;
		}
	}
	return Montage;
}

void BeatItAnim::Stop(ACharacter* Character, float BlendOut)
{
	if (UAnimInstance* AnimInstance = GetAnimInstance(Character))
	{
		AnimInstance->StopAllMontages(BlendOut);
	}
}
