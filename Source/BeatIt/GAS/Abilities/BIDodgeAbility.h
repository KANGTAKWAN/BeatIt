#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BIDodgeAbility.generated.h"

class UAnimMontage;

/**
 * 회피: 입력 방향(없으면 앞)으로 몸을 돌리고 DodgeMontage를 재생한다. 이동은 몽타주의 루트모션이 한다.
 * - 몽타주가 끝날 때까지 실행 중이다(회피 동작 중에는 다시 회피할 수 없음).
 * - 무적: 실행 중(몽타주가 끝날 때까지) 내내 State.Invulnerable 태그가 붙는다(ActivationOwnedTags). GE_Damage가 이 태그를 보고 무시한다.
 * - 비용: BP의 Cost Gameplay Effect Class(GE_Cost_Dodge, 스태미나).
 * - 공격과 서로 막는다: 공격 중에는 회피가, 회피 중에는 공격(Ability.Attack)이 실행되지 않는다.
 * - 막기 중에 회피하면 막기를 취소하고 나간다. 회피 중에는 막기를 시작할 수 없다.
 * - 몽타주는 PlayMontageAndWait 태스크로 재생한다. 블렌드 아웃 구간도 RootMotionScale을 유지한다(OnMontageBlendOut).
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

	/** 루트모션 배율을 1로 되돌린다(중간에 끊겨도). */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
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

	/** 블렌드 아웃 시작: 태스크가 방금 1로 되돌린 루트모션 배율을 다시 RootMotionScale로. Ability는 끝내지 않는다. */
	UFUNCTION()
	void OnMontageBlendOut();

	/** 몽타주가 완전히 끝나면(블렌드 아웃 포함) 정상 종료. */
	UFUNCTION()
	void OnMontageCompleted();

	/** 다른 몽타주에 끊기거나 Ability가 취소되면 취소로 종료. */
	UFUNCTION()
	void OnMontageInterrupted();
#pragma endregion
};
