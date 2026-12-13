#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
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

	TSharedPtr<FBIRollFire> ShowRollFire();

protected:
	UPROPERTY(EditDefaultsOnly, Category = "BI|Roll Fire")
	TObjectPtr<class UMaterialInterface> FireMaterial;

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
	void PrepareRollFire(bool bPreview = false);
	TArray<TWeakObjectPtr<class UMaterialBillboardComponent>> Flames;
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

	/** Health가 바뀔 때마다 ASC가 호출. 0이 되면 GameMode에 사망을 알린다. */
	void HandleHealthChanged(const FOnAttributeChangeData& Data);
#pragma endregion
};
