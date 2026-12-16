#pragma once

#include "CoreMinimal.h"
#include "Character/BICharacterBase.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayAbilitySpecHandle.h"
#include "Engine/TimerHandle.h"
#include "Player/BIHitReaction.h"
#include "BIPlayerCharacter.generated.h"

class UCameraComponent;
class UAnimSequence;
class UAnimMontage;
class UEnhancedInputComponent;
class UGameplayAbility;
class UGameplayEffect;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;
struct FOnAttributeChangeData;

/**
 * 플레이어 캐릭터(3인칭): 이동과 시점 조작, Ability(점프·공격·회피·막기), 스태미나 회복.
 * ASC·체력·사망 보고는 ABICharacterBase.
 * 메시·AnimBP·입력·초기화 GE·Ability는 BP_BIPlayerCharacter에서 지정한다.
 */
UCLASS()
class BEATIT_API ABIPlayerCharacter : public ABICharacterBase
{
	GENERATED_BODY()

public:
	ABIPlayerCharacter();
	UAnimSequence* GetDanceAnimation() const { return DanceAnimation; }
	float GetDanceHealFractionPerSecond() const { return DanceHealFractionPerSecond; }

	void PlayHitReaction(EBIHitReaction Reaction, TArray<int32>& UsedLightReactions);

protected:
	/** 한 공격 패턴에서 중복 없이 선택한다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Hit Reaction")
	TArray<TObjectPtr<UAnimMontage>> LightHitMontages;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Hit Reaction")
	TArray<TObjectPtr<UAnimMontage>> MediumHitMontages;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Hit Reaction")
	TObjectPtr<UAnimMontage> HeavyHitMontage;

#pragma region Lifecycle
	// 엔진이 정해진 순간에 부르는 콜백. 실제 일은 아래 영역의 함수에 맡긴다.
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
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

	/** 누르면 강공격 Ability를 실행한다(OnHeavyAttackPressed). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> HeavyAttackAction;

	/** 누르면 회피 Ability를 실행한다(OnDodgePressed). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> DodgeAction;

	/** 누르고 있는 동안 막기 Ability를 실행한다(OnBlockPressed / OnBlockReleased). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|Input")
	TObjectPtr<UInputAction> BlockAction;

private:
	/** 로컬 플레이어의 Enhanced Input에 DefaultMappingContexts를 등록한다. */
	void AddMappingContexts();

	/** 입력 액션을 처리 함수에 연결한다. */
	void BindInputActions(UEnhancedInputComponent* Input);

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
#pragma endregion

	UPROPERTY(EditDefaultsOnly, Category = "BI|Dance")
	TObjectPtr<UAnimSequence> DanceAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Dance", meta = (ClampMin = "0", Units = "s", DisplayName = "Dance Key 2 Start Time"))
	float DanceKey2StartTime = 7.666667f;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Dance", meta = (ClampMin = "0", Units = "s", DisplayName = "Dance Key 3 Start Time"))
	float DanceKey3StartTime = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Dance", meta = (ClampMin = "0", Units = "s", DisplayName = "Dance Key 4 Start Time"))
	float DanceKey4StartTime = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "BI|Dance", meta = (ClampMin = "0", ClampMax = "1"))
	float DanceHealFractionPerSecond = 0.1f;

	UPROPERTY()
	TObjectPtr<UInputAction> DanceAction;

	UPROPERTY()
	TObjectPtr<UInputAction> DanceKey2Action;

	UPROPERTY()
	TObjectPtr<UInputAction> DanceKey3Action;

	UPROPERTY()
	TObjectPtr<UInputAction> DanceKey4Action;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> DanceMappingContext;

	uint64 PendingDanceBeat = 0;
	FGameplayAbilitySpecHandle DanceAbilityHandle;

	void PlayDanceFromStart();
	void PlayDanceFromKey2();
	void PlayDanceFromKey3();
	void PlayDanceFromKey4();
	void QueueDance(float StartTime);
	/** 추던 춤과 다음 박에 예약된 춤을 모두 취소한다. 이동하거나 다른 동작 키를 누르면 부른다. */
	void StopDance();

	/** GameState의 OnMatchEnded에 연결. 이기면 하던 동작을 끊고 춤 1(처음부터)을 계속 반복한다. */
	UFUNCTION()
	void HandleMatchEnded(bool bPlayerWon);
	void ActivateDanceAbility(double CurrentBeat, float StartTime);

#pragma region GAS
protected:
	/** 부모(ASC 등록·초기화 GE) 뒤에 점프·공격·강공격·회피·막기 Ability를 부여하고, 스태미나 회복을 시작한다. */
	virtual void InitAbilitySystem() override;

	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayAbility> JumpAbility;

	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayAbility> AttackAbility;

	/** 단발 강공격(GA_BIPlayerHeavyAttack). 공격 중에는 Ability.Attack 태그로 서로 막힌다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayAbility> HeavyAttackAbility;

	/** 대시 + 짧은 무적(GA_BIPlayerDodge). 공격 중에는 막힌다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayAbility> DodgeAbility;

	/** 누르고 있는 동안 정면 피해 감소 + 스태미나 소모(GA_BIPlayerBlock). 공격·회피 중에는 막힌다. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayAbility> BlockAbility;

	/** 스태미나 자동 회복 GE(GE_StaminaRegen): Infinite + 주기 실행. */
	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS")
	TSubclassOf<UGameplayEffect> StaminaRegenEffect;

	/** 스태미나를 쓴 뒤 회복이 다시 시작되기까지 쉬는 시간(초). */
	UPROPERTY(EditDefaultsOnly, Category = "BI|GAS", meta = (ClampMin = "0"))
	float StaminaRegenDelay = 1.f;

private:
	/** Stamina 변화 구독. 줄어들면 회복을 멈추고 StaminaRegenDelay 뒤에 다시 건다. */
	void HandleStaminaChanged(const FOnAttributeChangeData& Data);

	/** 무한 주기 회복 GE(StaminaRegenEffect)를 건다. 이미 걸려 있으면 무시. */
	void StartStaminaRegen();

	/** 걸려 있는 회복 GE. 지울 때 이 핸들로 찾는다. */
	FActiveGameplayEffectHandle StaminaRegenHandle;
	FTimerHandle StaminaRegenDelayTimer;

	/** 점프 입력 → 점프 Ability 실행. */
	void OnJumpPressed();

	/** 공격 입력 → 공격 Ability 실행. */
	void OnAttackPressed();

	/** 강공격 입력 → 강공격 Ability 실행(단발이라 콤보 입력 이벤트는 보내지 않는다). */
	void OnHeavyAttackPressed();

	/** 회피 입력 → 회피 Ability 실행. */
	void OnDodgePressed();

	/** 막기 키 누름 → 막기 Ability 실행. */
	void OnBlockPressed();

	/** 막기 키 뗌 → 막기 Ability 취소. */
	void OnBlockReleased();

	/** GiveAbility가 돌려준 "부여된 Ability"의 식별자. 실행할 때 이걸로 찾는다. */
	FGameplayAbilitySpecHandle JumpHandle;
	FGameplayAbilitySpecHandle AttackHandle;
	FGameplayAbilitySpecHandle HeavyAttackHandle;
	FGameplayAbilitySpecHandle DodgeHandle;
	FGameplayAbilitySpecHandle BlockHandle;
#pragma endregion
};
