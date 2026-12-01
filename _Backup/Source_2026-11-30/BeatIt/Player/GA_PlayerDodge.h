#pragma once

#include "CoreMinimal.h"
#include "Player/GA_PlayerAbilityBase.h"
#include "GA_PlayerDodge.generated.h"

class UAnimSequenceBase;

/**
 * 스텝 회피: 입력 방향(없으면 뒤)으로 짧게 이동.
 * [InvulnStart, InvulnEnd] 구간에 State.Dodge.Invulnerable 부여.
 */
UCLASS()
class BEATIT_API UGA_PlayerDodge : public UGA_PlayerAbilityBase
{
	GENERATED_BODY()

public:
	UGA_PlayerDodge();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	void SetInvulnerable(bool bEnable);

	/** 이동 거리(cm). */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0"))
	float Distance = 320.f;

	/** 이동 시간(초). */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0.01"))
	float MoveSeconds = 0.25f;

	/** 이동 후 조작 불가 시간(초). */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0"))
	float RecoverySeconds = 0.12f;

	/** 회피 시작 기준 무적 시작/끝(초). */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge|Invulnerability", meta = (ClampMin = "0"))
	float InvulnStartSeconds = 0.03f;

	UPROPERTY(EditDefaultsOnly, Category = "Dodge|Invulnerability", meta = (ClampMin = "0"))
	float InvulnEndSeconds = 0.28f;

	UPROPERTY(EditDefaultsOnly, Category = "Dodge|Animation")
	TObjectPtr<UAnimSequenceBase> Animation;

	UPROPERTY(EditDefaultsOnly, Category = "Dodge|Animation", meta = (ClampMin = "0.05"))
	float AnimPlayRate = 1.8f;

private:
	bool bInvulnerable = false;
};
