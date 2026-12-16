#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "Audio/BISoundSlots.h"
#include "BICharacterBase.generated.h"

class UAbilitySystemComponent;
class UBIAttributeSet;
class UGameplayEffect;
struct FOnAttributeChangeData;
struct FBIRollFire;

USTRUCT(BlueprintType)
struct FBIFireAttachment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Fire")
	FName Bone;

	/** 본 또는 소켓 기준 로컬 위치(cm). */
	UPROPERTY(EditAnywhere, Category = "Fire", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0"))
	float Size = 0.82f;
};

/**
 * 플레이어·보스 공통: ASC + 체력, 초기화 GE, 체력 0이면 GameMode에 사망 보고.
 */
UCLASS(Abstract)
class BEATIT_API ABICharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ABICharacterBase();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "BI|Audio")
	TObjectPtr<UBISoundSlots> SoundSlots;

	bool AcceptSoundNotify(EBIAnimationSound Slot);

	/** 판정 결과에 따라 나는 효과음을 Location에서 한 번 재생한다. 슬롯이 비어 있으면 무시한다. */
	void PlaySlotSound(TObjectPtr<USoundBase> UBISoundSlots::* Slot, const FVector& Location) const;

	TSharedPtr<FBIRollFire> ShowRollFire();

protected:
	UPROPERTY(EditDefaultsOnly, Category = "BI|Roll Fire")
	TObjectPtr<class UParticleSystem> FireSystem;

	UPROPERTY(EditAnywhere, Category = "BI|Roll Fire", meta = (TitleProperty = "Bone"))
	TArray<FBIFireAttachment> FireAttachments;

	UPROPERTY(EditAnywhere, Category = "BI|Roll Fire", meta = (ClampMin = "0"))
	float FireScale = 1.f;

#if WITH_EDITORONLY_DATA
	/** 에디터 뷰포트에서만 불꽃을 표시합니다. 게임 중에는 공격과 피격에 따라 표시됩니다. */
	UPROPERTY(EditAnywhere, Category = "BI|Roll Fire")
	bool bPreviewRollFire = false;
#endif

#if WITH_EDITOR
	virtual void OnConstruction(const FTransform& Transform) override;
#endif

private:
	// 애님 노티파이는 여러 캐릭터가 공유하므로 발소리 간격 기록은 캐릭터마다 보관한다.
	double LastFootstepTime = -1.0;

	void PrepareRollFire(bool bPreview = false);
	TArray<TWeakObjectPtr<class UParticleSystemComponent>> Flames;
	TWeakPtr<FBIRollFire> ActiveFire;

#pragma region Lifecycle
protected:
	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;
#pragma endregion

#pragma region GAS
public:
	/** GAS가 "이 액터의 ASC는 어디 있나"를 물을 때 대답한다. */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystem; }

protected:
	/** ASC에 주인·몸 등록 → 초기화 GE 적용. 빙의 시 한 번. 자식은 Super 뒤에 Ability 부여를 덧붙인다. */
	virtual void InitAbilitySystem();

	UPROPERTY(VisibleAnywhere, Category = "BI|GAS")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	/** ASC에 등록되는 수치 목록. 생성자에서 서브오브젝트로 만들면 ASC가 자동으로 찾는다. */
	UPROPERTY()
	TObjectPtr<UBIAttributeSet> Attributes;

	/** 시작할 때 한 번 적용해 체력 초기값을 넣는 GE. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayEffect> InitStatsEffect;

private:
	/** Health 변화 알림을 구독한다. */
	void BindHealthChanged();

	/** Health가 바뀔 때마다 ASC가 호출. 0이 되면 GameMode에 사망을 알리고 Die를 부른다. */
	void HandleHealthChanged(const FOnAttributeChangeData& Data);
#pragma endregion

#pragma region Death
protected:
	/** 체력이 0이 되면 한 번 재생하고 마지막 자세로 멈춰 있는다(BP_BIBoss: Death_A). 비우면 재생하지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Death")
	TObjectPtr<UAnimSequenceBase> DeathAnimation;

private:
	/** 실행 중인 Ability를 끊고, 움직임과 충돌을 멈추고, 사망 애니메이션을 재생한다. */
	void Die();

	bool bDead = false;
#pragma endregion
};
