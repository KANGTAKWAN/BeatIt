#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BIJumpAbility.generated.h"

/**
 * 고정 높이 점프. 뛰자마자 끝난다(공중 상태를 붙잡고 있지 않음).
 */
UCLASS()
class BEATIT_API UBIJumpAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	/** 캐릭터가 지금 뛸 수 있을 때만(땅 위 등) 실행을 허락한다. */
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
