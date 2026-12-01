#pragma once

#include "CoreMinimal.h"
#include "Characters/BeatItCharacterBase.h"
#include "GameplayAbilitySpecHandle.h"
#include "BeatItPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UGameplayAbility;
struct FInputActionValue;

/**
 * 플레이어(3인칭). 약공격 = 빠른 주먹, 강공격 = 회전 발차기, 스텝 회피.
 * 입력 에셋을 지정하지 않으면 기본 키 배치를 런타임에 만든다:
 *   이동 WASD / 왼쪽 스틱, 시점 마우스 / 오른쪽 스틱,
 *   약공격 마우스 왼쪽 / 게임패드 X(Face Left), 강공격 마우스 오른쪽 / Y(Face Top),
 *   회피 Space / B(Face Right), 재도전 R / Start
 */
UCLASS()
class BEATIT_API ABeatItPlayerCharacter : public ABeatItCharacterBase
{
	GENERATED_BODY()

public:
	ABeatItPlayerCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void ResetForRetry() override;

	/** 마지막 이동 입력의 월드 방향(없으면 0). */
	FVector GetDesiredMoveDirection() const { return LastMoveInputWorld; }

	/** 공격 시작 시 입력 방향으로 즉시 돈다. */
	void FaceDesiredDirection();

	/** 스태미나를 쓰면 호출 → 회복 지연 리셋. */
	void NotifyStaminaSpent();

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void OnDamaged(float Amount) override;
	virtual void NotifyControllerChanged() override;

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void OnLightAttack();
	void OnHeavyAttack();
	void OnDodge();
	void OnRetry();

	void EnsureDefaultInput();
	void GrantAbilities();
	void RegenStamina(float DeltaSeconds);
	bool IsActionLocked() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	// --- 능력 ---
	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|Abilities")
	TSubclassOf<UGameplayAbility> LightAttackAbility;

	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|Abilities")
	TSubclassOf<UGameplayAbility> HeavyAttackAbility;

	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|Abilities")
	TSubclassOf<UGameplayAbility> DodgeAbility;

	// --- 스태미나 회복 ---
	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|Stamina", meta = (ClampMin = "0"))
	float StaminaRegenPerSecond = 45.f;

	/** 마지막 소모 후 회복 시작까지 대기(초). */
	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|Stamina", meta = (ClampMin = "0"))
	float StaminaRegenDelay = 0.6f;

	// --- 피격 ---
	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|HitReact")
	TObjectPtr<UAnimSequenceBase> HitReactAnimation;

	/** 피격 후 행동 불가 시간(초). */
	UPROPERTY(EditDefaultsOnly, Category = "BeatIt|HitReact", meta = (ClampMin = "0"))
	float HitStunSeconds = 0.4f;

	// --- 입력(비우면 기본값 생성) ---
	UPROPERTY(EditAnywhere, Category = "BeatIt|Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, Category = "BeatIt|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category = "BeatIt|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, Category = "BeatIt|Input")
	TObjectPtr<UInputAction> LightAttackAction;

	UPROPERTY(EditAnywhere, Category = "BeatIt|Input")
	TObjectPtr<UInputAction> HeavyAttackAction;

	UPROPERTY(EditAnywhere, Category = "BeatIt|Input")
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditAnywhere, Category = "BeatIt|Input")
	TObjectPtr<UInputAction> RetryAction;

private:
	FGameplayAbilitySpecHandle LightHandle;
	FGameplayAbilitySpecHandle HeavyHandle;
	FGameplayAbilitySpecHandle DodgeHandle;

	FVector LastMoveInputWorld = FVector::ZeroVector;
	double LastStaminaSpendTime = -1000.0;
	bool bAbilitiesGranted = false;
	FTimerHandle HitStunTimer;
};
