#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Audio/BISoundSlots.h"
#include "BIAnimNotify_Sound.generated.h"

/**
 * 일회성 효과음. Sound를 지정하면 그 소리를, 비워 두면 캐릭터의 공용 사운드 설정에서 Slot의 소리를 재생한다.
 * 애니메이션 에디터 미리보기에서는 Sound만 재생된다(미리보기 캐릭터에는 사운드 설정이 없다).
 */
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

	/** 한 애니메이션에서만 쓰는 클립(보스 공격 등). 지정하면 Slot보다 우선한다. */
	UPROPERTY(EditAnywhere, Category = "BI|Audio")
	TObjectPtr<USoundBase> Sound;
};
