#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BIAttackAbility.generated.h"

class UAnimInstance;
class UAnimMontage;
class UGameplayEffect;

/**
 * 근접 연속 공격: 몽타주의 섹션(Attack1 → Attack2 → …)이 한 타씩.
 * - 타격 프레임 AnimNotify(Event.Attack.Hit) → 앞쪽 박스 범위 안의 ASC 대상에게 피해 GE.
 * - 공격 중 공격 키 재입력(Event.Attack.Input) → 다음 섹션을 예약만 한다.
 * - 넘어갈 시점 AnimNotify(Event.Attack.Next) → 예약이 있으면 다음 섹션으로 점프하며
 *   관성 블렌딩(Inertialization)으로 자세를 부드럽게 잇는다(AnimBP에 Inertialization 노드 필요).
 *   예약이 없으면 섹션 끝에서 몽타주가 끝나고 Ability도 끝난다.
 * - 비용: BP의 Cost Gameplay Effect Class(스태미나). 첫 타는 CommitAbility, 이어지는 타는 넘어갈 때마다 CommitAbilityCost.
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

	/** 판정 박스 중심: 캐릭터 앞쪽으로 이만큼(cm). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	float HitForwardOffset = 100.f;

	/** 판정 박스 절반 크기(cm). X=앞뒤, Y=좌우, Z=위아래. 캐릭터가 바라보는 방향(Yaw) 기준으로 회전한다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack", meta = (ClampMin = "0"))
	FVector HitBoxExtent = FVector(80.f, 60.f, 50.f);

private:
	/** AnimNotify가 보낸 Event.Attack.Hit를 받았을 때: 판정(FindHitTargets) → 대상마다 피해(ApplyDamage). */
	UFUNCTION()
	void OnHitEvent(FGameplayEventData Payload);

	/** 캐릭터 앞 판정 박스와 겹치는 Pawn 액터 목록. 자기 자신 제외, 액터당 한 번. 디버그 박스도 그린다. */
	TArray<AActor*> FindHitTargets() const;

	/** 대상에게 피해 GE(DamageEffect)를 적용한다. ASC가 없는 대상은 건너뛴다. */
	void ApplyDamage(AActor* Target) const;

	/**
	 * 공격 중 재입력(Event.Attack.Input): 현재 섹션의 다음 섹션을 PendingSection에 예약만 한다.
	 * 이미 예약했거나 마지막 타·블렌드 아웃 중이면 무시. 실제 전환은 Event.Attack.Next에서.
	 */
	UFUNCTION()
	void OnComboInput(FGameplayEventData Payload);

	/** 넘어갈 시점(Event.Attack.Next): 예약된 섹션이 있으면 관성 블렌딩과 함께 점프한다. */
	UFUNCTION()
	void OnComboTransition(FGameplayEventData Payload);

	/** 몽타주가 끝나거나 끊기면 Ability도 끝낸다. */
	UFUNCTION()
	void OnMontageFinished();
#pragma endregion

#pragma region Animation
protected:
	/**
	 * 섹션마다 한 타. 각 섹션에 Hit 노티파이(Event.Attack.Hit), 마지막을 뺀 섹션에는 그 뒤에 Next 노티파이(Event.Attack.Next).
	 * Next는 Hit보다 뒤, 섹션 끝 - Blend Out 시간(기본 0.25초)보다 앞에 둔다(늦으면 몽타주가 먼저 끝나기 시작한다).
	 * 섹션 연결은 에디터(Montage Sections → Clear)에서 끊어 둘 것. 이어져 있으면 한 번 눌러도 끝까지 재생된다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TObjectPtr<UAnimMontage> AttackMontage;

	/** 다음 타로 넘어갈 때 관성 블렌딩으로 자세를 섞는 시간(초). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack", meta = (ClampMin = "0"))
	float ComboBlendTime = 0.3f;

private:
	UAnimInstance* GetAnimInstance() const;

	/** 넘어가기로 예약된 다음 섹션. None이면 예약 없음. */
	FName PendingSection;
#pragma endregion
};
