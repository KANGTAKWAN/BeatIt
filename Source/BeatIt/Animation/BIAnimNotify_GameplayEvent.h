#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "BIAnimNotify_GameplayEvent.generated.h"

/**
 * 몽타주의 특정 프레임에서 메시 주인의 ASC로 GameplayEvent를 보낸다.
 * 공격 Ability가 WaitGameplayEvent로 이 이벤트를 기다렸다가 타격 판정을 한다.
 */
UCLASS(meta = (DisplayName = "BI Gameplay Event"))
class BEATIT_API UBIAnimNotify_GameplayEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	UBIAnimNotify_GameplayEvent();

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;

private:
	UPROPERTY(EditAnywhere, Category = "BI")
	FGameplayTag EventTag;
};
