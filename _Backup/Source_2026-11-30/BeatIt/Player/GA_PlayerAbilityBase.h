#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_PlayerAbilityBase.generated.h"

class ABeatItPlayerCharacter;

/**
 * 플레이어 행동 Ability 공통.
 * - 스태미나 비용: 스태미나가 0보다 크면 사용 가능(소울라이크식, 부족분은 0에서 멈춤).
 * - 실행 중 State.Action 부여 → 다른 행동·이동 입력 차단.
 * - 시간 진행은 월드 타이머로 하고, 종료/취소 시 전부 해제한다.
 */
UCLASS(Abstract)
class BEATIT_API UGA_PlayerAbilityBase : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_PlayerAbilityBase();

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

protected:
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	ABeatItPlayerCharacter* GetPlayer() const;

	/** 이 Ability가 끝나면 자동 해제되는 타이머. */
	void StartTimer(float Delay, TFunction<void()> Callback);
	void FinishAbility();

	UPROPERTY(EditDefaultsOnly, Category = "Cost", meta = (ClampMin = "0"))
	float StaminaCost = 0.f;

private:
	TArray<FTimerHandle> Timers;
};
