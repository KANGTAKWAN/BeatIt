#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BIAttackAbility.generated.h"

class UAnimInstance;
class UAnimMontage;
class UGameplayEffect;

/**
 * 근접 연속 공격: 몽타주의 섹션(Attack1 → Attack2 → …)이 한 타씩.
 * - 타격 프레임 AnimNotify(Event.Attack.Hit) → 앞쪽 구 범위 안의 ASC 대상에게 피해 GE.
 * - 공격 중 공격 키 재입력(Event.Attack.Input) → "현재 섹션 끝 - ComboBlendTime"에 다음 섹션으로 점프하며
 *   관성 블렌딩(Inertialization)으로 자세를 부드럽게 잇는다(AnimBP에 Inertialization 노드 필요).
 *   입력이 없으면 섹션 끝에서 몽타주가 끝나고 Ability도 끝난다.
 * 수치·몽타주는 BP 하위 클래스(GA_BIPlayerAttack)에서 지정한다.
 */
UCLASS()
class BEATIT_API UBIAttackAbility : public UGameplayAbility
{
	GENERATED_BODY()

#pragma region GAS
public:
	UBIAttackAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** 적중 대상에게 적용할 피해 GE(GE_Damage). 피해량은 SetByCaller(Data.Damage)로 넘긴다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TSubclassOf<UGameplayEffect> DamageEffect;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack", meta = (ClampMin = "0"))
	float Damage = 20.f;

	/** 판정 구 중심: 캐릭터 앞쪽으로 이만큼(cm). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	float HitForwardOffset = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack", meta = (ClampMin = "0"))
	float HitRadius = 80.f;

private:
	/** AnimNotify가 보낸 Event.Attack.Hit를 받았을 때: 구 범위 판정 + 피해 GE 적용. */
	UFUNCTION()
	void OnHitEvent(FGameplayEventData Payload);

	/** 공격 중 재입력(Event.Attack.Input): 다음 섹션을 예약하고, 넘어갈 시점까지 WaitDelay로 기다린다. */
	UFUNCTION()
	void OnComboInput(FGameplayEventData Payload);

	/** 몽타주가 끝나거나 끊기면 Ability도 끝낸다. */
	UFUNCTION()
	void OnMontageFinished();
#pragma endregion

#pragma region Animation
protected:
	/** 섹션마다 한 타. 각 섹션에 Hit 노티파이(Event.Attack.Hit). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TObjectPtr<UAnimMontage> AttackMontage;

	/**
	 * 다음 타로 넘어갈 때 자세를 섞는 시간(초). 현재 타가 이만큼 남았을 때 넘어간다.
	 * 몽타주 Blend Out 시간(기본 0.25초)보다 길어야 섹션 끝 자동 블렌드 아웃보다 먼저 넘어간다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack", meta = (ClampMin = "0"))
	float ComboBlendTime = 0.3f;

private:
	UAnimInstance* GetAnimInstance() const;

	/** 섹션이 저절로 이어지지 않게 끊어 둔다. 다음 타는 입력이 있을 때만 이어 붙인다. */
	void UnlinkSections() const;

	/** 현재 섹션의 다음 섹션을 예약한다. 이미 예약했거나 마지막 타·블렌드 아웃 중이면 false. */
	bool ReserveNextSection();

	/** 지금부터 다음 섹션으로 넘어갈 시점(현재 섹션 끝 - ComboBlendTime)까지 남은 실제 초. */
	float GetSecondsUntilComboBlend() const;

	/** 예약된 다음 섹션으로 점프 + 관성 블렌딩 요청. */
	UFUNCTION()
	void GoToPendingSection();

	/** 넘어가기로 예약된 다음 섹션. None이면 예약 없음. */
	FName PendingSection;
#pragma endregion
};
