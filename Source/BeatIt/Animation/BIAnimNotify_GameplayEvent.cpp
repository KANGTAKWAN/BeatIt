#include "Animation/BIAnimNotify_GameplayEvent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "GAS/BIGameplayTags.h"

UBIAnimNotify_GameplayEvent::UBIAnimNotify_GameplayEvent()
{
	EventTag = BITags::Event_Attack_Hit;
}

void UBIAnimNotify_GameplayEvent::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	// 몽타주 에디터 미리보기 액터처럼 ASC가 없는 주인이면 조용히 넘어간다.
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(MeshComp->GetOwner());
	if (!ASC)
	{
		return;
	}
	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	ASC->HandleGameplayEvent(EventTag, &Payload);
}

FString UBIAnimNotify_GameplayEvent::GetNotifyName_Implementation() const
{
	// 몽타주 타임라인에 태그 이름이 보이도록.
	return EventTag.IsValid() ? EventTag.ToString() : Super::GetNotifyName_Implementation();
}
