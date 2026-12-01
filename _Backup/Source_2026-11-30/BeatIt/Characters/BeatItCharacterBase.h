#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "BeatItCharacterBase.generated.h"

class UAbilitySystemComponent;
class UBeatItAttributeSet;
class UAnimSequenceBase;
struct FOnAttributeChangeData;

/** 플레이어와 보스 공통: ASC + Attribute Set, 마네킹 메시, 피격·사망 처리, 재도전 초기화. */
UCLASS(Abstract)
class BEATIT_API ABeatItCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ABeatItCharacterBase();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystem; }

	UFUNCTION(BlueprintPure, Category = "BeatIt")
	UBeatItAttributeSet* GetAttributes() const { return Attributes; }

	UFUNCTION(BlueprintPure, Category = "BeatIt")
	bool IsDead() const;

	/** 재도전: 모든 Ability 취소, 상태 태그 제거, 자원 최대치, 시작 위치로 이동. */
	virtual void ResetForRetry();

protected:
	virtual void PossessedBy(AController* NewController) override;
	virtual void BeginPlay() override;

	void InitAbilityActorInfo();
	virtual void OnDeath();
	/** 체력이 줄었고 아직 살아 있을 때. */
	virtual void OnDamaged(float Amount) {}

	/** 3인칭 템플릿 마네킹 메시 + ABP_Unarmed 적용. Scale은 캡슐과 메시를 함께 키운다. */
	void SetupMannequin(float Scale);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BeatIt")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UBeatItAttributeSet> Attributes;

	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|Animation")
	TObjectPtr<UAnimSequenceBase> DeathAnimation;

private:
	void HandleHealthChanged(const FOnAttributeChangeData& Data);

	FTransform SpawnTransform;
};
