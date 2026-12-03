#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BIDodgeAbility.generated.h"

class UAnimMontage;

/**
 * 회피: 입력 방향(없으면 앞)으로 몸을 돌리고 DodgeMontage를 재생한다. 이동은 몽타주의 루트모션이 한다.
 * - 몽타주가 끝날 때까지 실행 중이다(회피 동작 중에는 다시 회피할 수 없음).
 * - 무적: 시작부터 InvulnerableDuration 동안만 State.Invulnerable 태그를 붙인다. GE_Damage가 이 태그를 보고 무시한다.
 * - 비용: BP의 Cost Gameplay Effect Class(GE_Cost_Dodge, 스태미나).
 * - 공격 중에는 공격 Ability가 Ability.Dodge를 막아 실행되지 않는다.
 * 수치·몽타주는 BP 하위 클래스(GA_BIPlayerDodge)에서 지정한다.
 */
UCLASS()
class BEATIT_API UBIDodgeAbility : public UGameplayAbility
{
	GENERATED_BODY()

#pragma region GAS
public:
	UBIDodgeAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** 무적 태그를 떼고 루트모션 배율을 1로 되돌린다(중간에 끊겨도). */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** 무적 시간(초). 회피 동작 시작부터 센다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Dodge", meta = (ClampMin = "0"))
	float InvulnerableDuration = 0.3f;

private:
	/** 무적 태그를 뗀다. 이미 없으면 아무것도 하지 않는다. */
	UFUNCTION()
	void RemoveInvulnerable();

	/** 지금 무적 태그를 붙여 두었는가(두 번 떼지 않도록). */
	bool bInvulnerable = false;
#pragma endregion

#pragma region Animation
protected:
	/** 회피 동작(AM_BIDodge). 루트모션이 켜진 애니메이션이어야 캐릭터가 움직인다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Dodge")
	TObjectPtr<UAnimMontage> DodgeMontage;

	/** 루트모션 이동 거리 배율. 1이면 애니메이션 그대로, 낮출수록 짧게 나간다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Dodge", meta = (ClampMin = "0"))
	float RootMotionScale = 0.6f;

	/**
	 * 몽타주 재생 속도. 높일수록 동작이 빨리 끝난다(거리는 그대로).
	 * 이동 속도 ≈ RootMotionScale × PlayRate 이므로, 둘의 곱을 1 근처로 두면 원래 속도로 더 짧게 나간다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Dodge", meta = (ClampMin = "0.01"))
	float PlayRate = 1.f;

private:
	/** 마지막 이동 입력 방향(없으면 지금 바라보는 방향)으로 캐릭터를 즉시 돌린다. 루트모션은 앞으로만 나가기 때문. */
	void FaceDodgeDirection() const;

	/** 몽타주가 완전히 끝나거나(블렌드 아웃 포함) 끊기면 Ability도 끝낸다. */
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);
#pragma endregion
};
