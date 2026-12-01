#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "BeatItCombat.generated.h"

class UAbilitySystemComponent;

/**
 * 공용 피해 GE: 체력·자세를 SetByCaller 값만큼 깎는다.
 * SetByCaller 이름: BeatItCombat::HealthDamageName / PoiseDamageName (양수 = 피해량).
 */
UCLASS()
class BEATIT_API UGE_BeatItDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BeatItDamage();
};

namespace BeatItCombat
{
	extern BEATIT_API const FName HealthDamageName;
	extern BEATIT_API const FName PoiseDamageName;

	/** 콘솔 BeatIt.ShowHitboxes 1 → 판정·예고 구 표시 */
	BEATIT_API bool ShouldDrawHitboxes();

	enum class EHitResult : uint8
	{
		Hit,
		Dodged,     // 회피 무적
		Ignored,    // 사망 등
	};

	/** 구 범위 안의 ASC 보유 액터(자신 제외)를 모은다. */
	BEATIT_API void FindTargetsInSphere(const AActor* Instigator, const FVector& Center, float Radius,
		TArray<UAbilitySystemComponent*>& OutTargets);

	/**
	 * 피해 적용. 대상이 회피 무적이면 적용하지 않는다.
	 * EffectClass가 비면 UGE_BeatItDamage 사용.
	 */
	BEATIT_API EHitResult ApplyHit(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target,
		float HealthDamage, float PoiseDamage, TSubclassOf<UGameplayEffect> EffectClass = nullptr);
}
