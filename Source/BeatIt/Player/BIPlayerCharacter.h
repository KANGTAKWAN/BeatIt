#pragma once

#include "CoreMinimal.h"
#include "Character/BICharacterBase.h"
#include "GameplayAbilitySpecHandle.h"
#include "BIPlayerCharacter.generated.h"

class UCameraComponent;
class UEnhancedInputComponent;
class UGameplayAbility;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * 플레이어 캐릭터(3인칭): 이동과 시점 조작, Ability(점프·공격).
 * ASC·체력·사망 보고는 ABICharacterBase.
 * 메시·AnimBP·입력·초기화 GE·Ability는 BP_BIPlayerCharacter에서 지정한다.
 */
UCLASS()
class BEATIT_API ABIPlayerCharacter : public ABICharacterBase
{
	GENERATED_BODY()

public:
	ABIPlayerCharacter();

#pragma region Lifecycle
	// 엔진이 정해진 순간에 부르는 콜백. 실제 일은 아래 영역의 함수에 맡긴다.
protected:
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
#pragma endregion

#pragma region Camera & Input
protected:
	UPROPERTY(VisibleAnywhere, Category = "BI|Camera")
	TObjectPtr<USpringArmComponent> SpringArmComponent;

	UPROPERTY(VisibleAnywhere, Category = "BI|Camera")
	TObjectPtr<UCameraComponent> CameraComponent;

	/** 조종을 시작할 때 추가할 매핑 컨텍스트(키 배치). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> MoveAction;

	/** 마우스·오른쪽 스틱 시점(한 액션에 두 키를 매핑). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> LookAction;

	/** 누르면 점프 Ability를 실행한다(OnJumpPressed). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> JumpAction;

	/** 누르면 공격 Ability를 실행한다(OnAttackPressed). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> AttackAction;

private:
	/** 로컬 플레이어의 Enhanced Input에 DefaultMappingContexts를 등록한다. */
	void AddMappingContexts();

	/** 입력 액션을 처리 함수에 연결한다. */
	void BindInputActions(UEnhancedInputComponent* Input);

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
#pragma endregion

#pragma region GAS
protected:
	/** 부모(ASC 등록·초기화 GE) 뒤에 점프·공격 Ability를 부여한다. */
	virtual void InitAbilitySystem() override;

	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayAbility> JumpAbility;

	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayAbility> AttackAbility;

private:
	/** 점프 입력 → 점프 Ability 실행. */
	void OnJumpPressed();

	/** 공격 입력 → 공격 Ability 실행. */
	void OnAttackPressed();

	/** GiveAbility가 돌려준 "부여된 Ability"의 식별자. 실행할 때 이걸로 찾는다. */
	FGameplayAbilitySpecHandle JumpHandle;
	FGameplayAbilitySpecHandle AttackHandle;
#pragma endregion
};
