#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BIBlockAbility.generated.h"

class UAnimMontage;
class UAudioComponent;
class UGameplayEffect;

/**
 * 막기: 키를 누르고 있는 동안 실행 중이고, 떼면 캐릭터가 취소한다(ABIPlayerCharacter::OnBlockReleased).
 * - 실행 중에는 State.Blocking 태그가 붙는다(ActivationOwnedTags).
 * - 피해가 들어오면 AttributeSet이 TryBlock을 부른다. 정면(BlockAngle 안)에서 온 공격만 막는다:
 *   피해를 DamageReduction만큼 줄이고 비용 GE(BlockCostEffect)로 스태미나를 쓴다.
 *   스태미나가 모자라면 가드 브레이크: 막지 못하고(피해 그대로) 막기가 풀린다.
 * - 공격·회피와 서로 막는다: 막기 중에는 공격이 안 나가고, 공격·회피 중에는 막기를 시작할 수 없다.
 *   회피는 막기를 취소하고 나간다(UBIDodgeAbility).
 * 수치·몽타주는 BP 하위 클래스(GA_BIPlayerBlock)에서 지정한다.
 */
UCLASS()
class BEATIT_API UBIBlockAbility : public UGameplayAbility
{
	GENERATED_BODY()

#pragma region GAS
public:
	UBIBlockAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/**
	 * 들어오는 피해를 막아 본다. 막았으면 InOutDamage(양수)를 줄이고 스태미나를 쓴 뒤 true.
	 * 뒤·옆에서 왔거나 스태미나가 모자라면(가드 브레이크) 그대로 두고 false.
	 * @param Attacker  피해를 준 액터(방향 판정용). 없으면 정면으로 본다.
	 */
	bool TryBlock(const AActor* Attacker, float& InOutDamage);

protected:
	/** 막았을 때 줄이는 피해 비율. 0.8 = 80% 감소(20%만 받음), 1 = 완전히 막음. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Block", meta = (ClampMin = "0", ClampMax = "1"))
	float DamageReduction = 0.8f;

	/**
	 * 한 번 막을 때마다 자신에게 적용하는 비용 GE(GE_Cost_Block: Instant, Stamina 감소). 소모량은 GE 에셋에서 정한다.
	 * 적용하면 스태미나가 0 아래로 내려가는 상황이면 가드 브레이크. 비우면 막아도 스태미나를 쓰지 않는다.
	 * (Ability의 Cost GE는 실행 시작 때 한 번만 내므로 쓰지 않는다.)
	 */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Block")
	TSubclassOf<UGameplayEffect> BlockCostEffect;

	/** 막을 수 있는 정면 범위(도). 120이면 바라보는 방향 좌우 60도씩. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Block", meta = (ClampMin = "0", ClampMax = "360"))
	float BlockAngle = 120.f;

private:
	/** Attacker가 캐릭터 정면 BlockAngle 안에 있는가(높이는 무시). */
	bool IsInFront(const AActor* Attacker) const;
#pragma endregion

#pragma region Audio
private:
	/** 막기 시작음(UBISoundSlots::BlockStart). 막기가 끝나면 페이드아웃한다. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StartSound;
#pragma endregion

#pragma region Animation
protected:
	/** 막기 자세 몽타주(선택, AM_BIBlock). 키를 뗄 때까지 자세를 유지하려면 에셋에서 섹션 루프를 걸어 둬야 한다. 없어도 막기는 동작한다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Block")
	TObjectPtr<UAnimMontage> BlockMontage;
#pragma endregion
};
