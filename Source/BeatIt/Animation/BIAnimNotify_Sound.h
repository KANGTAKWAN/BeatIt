#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Audio/BISoundSlots.h"
#include "BIAnimNotify_Sound.generated.h"

/** 캐릭터의 공용 사운드 설정에서 일회성 효과음을 선택한다. */
UCLASS(meta = (DisplayName = "BI Sound"))
class BEATIT_API UBIAnimNotify_Sound : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, Category = "BI|Audio")
	EBIAnimationSound Slot = EBIAnimationSound::None;
};
