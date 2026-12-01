#include "Player/BeatItPlayerCharacter.h"

#include "Player/GA_PlayerAttack.h"
#include "Player/GA_PlayerDodge.h"
#include "GAS/BeatItAttributeSet.h"
#include "GAS/BeatItGameplayTags.h"
#include "BeatItGameMode.h"
#include "AbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputActionValue.h"
#include "Characters/BeatItAnimUtils.h"
#include "Animation/AnimSequenceBase.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

ABeatItPlayerCharacter::ABeatItPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	SetupMannequin(1.f);

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> HitReact(
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01"));
	HitReactAnimation = HitReact.Object;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 720.f, 0.f);
	Move->MaxWalkSpeed = 450.f;
	Move->BrakingDecelerationWalking = 2000.f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 450.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 80.f);
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	LightAttackAbility = UGA_PlayerAttack::StaticClass();
	HeavyAttackAbility = UGA_PlayerHeavyAttack::StaticClass();
	DodgeAbility = UGA_PlayerDodge::StaticClass();
}

void ABeatItPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	GrantAbilities();
}

void ABeatItPlayerCharacter::GrantAbilities()
{
	if (bAbilitiesGranted || !AbilitySystem)
	{
		return;
	}
	bAbilitiesGranted = true;

	if (LightAttackAbility) LightHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(LightAttackAbility));
	if (HeavyAttackAbility) HeavyHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(HeavyAttackAbility));
	if (DodgeAbility)       DodgeHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(DodgeAbility));
}

// ---------------------------------------------------------------------------
// 입력
// ---------------------------------------------------------------------------

void ABeatItPlayerCharacter::EnsureDefaultInput()
{
	auto MakeAction = [this](TObjectPtr<UInputAction>& Action, const TCHAR* Name, EInputActionValueType Type)
	{
		if (!Action)
		{
			Action = NewObject<UInputAction>(this, Name);
			Action->ValueType = Type;
		}
	};

	MakeAction(MoveAction, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	MakeAction(LookAction, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	MakeAction(LightAttackAction, TEXT("IA_LightAttack"), EInputActionValueType::Boolean);
	MakeAction(HeavyAttackAction, TEXT("IA_HeavyAttack"), EInputActionValueType::Boolean);
	MakeAction(DodgeAction, TEXT("IA_Dodge"), EInputActionValueType::Boolean);
	MakeAction(RetryAction, TEXT("IA_Retry"), EInputActionValueType::Boolean);

	if (MappingContext)
	{
		return;
	}

	UInputMappingContext* Context = NewObject<UInputMappingContext>(this, TEXT("IMC_BeatItDefault"));
	MappingContext = Context;

	auto AddSwizzle = [Context](FEnhancedActionKeyMapping& Mapping)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Context)); // 기본 YXZ: 1D 값을 Y축으로
	};
	auto AddNegate = [Context](FEnhancedActionKeyMapping& Mapping, bool bX, bool bY)
	{
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(Context);
		Negate->bX = bX;
		Negate->bY = bY;
		Negate->bZ = false;
		Mapping.Modifiers.Add(Negate);
	};

	// 이동: X = 오른쪽, Y = 앞
	AddSwizzle(Context->MapKey(MoveAction, EKeys::W));
	{
		FEnhancedActionKeyMapping& S = Context->MapKey(MoveAction, EKeys::S);
		AddSwizzle(S);
		AddNegate(S, true, true);
	}
	AddNegate(Context->MapKey(MoveAction, EKeys::A), true, false);
	Context->MapKey(MoveAction, EKeys::D);
	Context->MapKey(MoveAction, EKeys::Gamepad_Left2D);

	// 시점: Y 반전(위로 밀면 위를 봄)
	AddNegate(Context->MapKey(LookAction, EKeys::Mouse2D), false, true);
	AddNegate(Context->MapKey(LookAction, EKeys::Gamepad_Right2D), false, true);

	Context->MapKey(LightAttackAction, EKeys::LeftMouseButton);
	Context->MapKey(LightAttackAction, EKeys::Gamepad_FaceButton_Left);
	Context->MapKey(HeavyAttackAction, EKeys::RightMouseButton);
	Context->MapKey(HeavyAttackAction, EKeys::Gamepad_FaceButton_Top);
	Context->MapKey(DodgeAction, EKeys::SpaceBar);
	Context->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);
	Context->MapKey(RetryAction, EKeys::R);
	Context->MapKey(RetryAction, EKeys::Gamepad_Special_Right);
}

void ABeatItPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	EnsureDefaultInput();
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}
}

void ABeatItPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	EnsureDefaultInput();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}

	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABeatItPlayerCharacter::Move);
	Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &ABeatItPlayerCharacter::Move);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ABeatItPlayerCharacter::Look);
	Input->BindAction(LightAttackAction, ETriggerEvent::Started, this, &ABeatItPlayerCharacter::OnLightAttack);
	Input->BindAction(HeavyAttackAction, ETriggerEvent::Started, this, &ABeatItPlayerCharacter::OnHeavyAttack);
	Input->BindAction(DodgeAction, ETriggerEvent::Started, this, &ABeatItPlayerCharacter::OnDodge);
	Input->BindAction(RetryAction, ETriggerEvent::Started, this, &ABeatItPlayerCharacter::OnRetry);
}

void ABeatItPlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller || Axis.IsNearlyZero())
	{
		LastMoveInputWorld = FVector::ZeroVector;
		return;
	}

	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	LastMoveInputWorld = (Forward * Axis.Y + Right * Axis.X).GetClampedToMaxSize(1.f);

	if (!IsActionLocked())
	{
		AddMovementInput(LastMoveInputWorld);
	}
}

void ABeatItPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

bool ABeatItPlayerCharacter::IsActionLocked() const
{
	return AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Action)
		|| AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Stagger)
		|| AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Dead);
}

void ABeatItPlayerCharacter::OnLightAttack() { AbilitySystem->TryActivateAbility(LightHandle); }
void ABeatItPlayerCharacter::OnHeavyAttack() { AbilitySystem->TryActivateAbility(HeavyHandle); }
void ABeatItPlayerCharacter::OnDodge()       { AbilitySystem->TryActivateAbility(DodgeHandle); }

void ABeatItPlayerCharacter::OnRetry()
{
	if (ABeatItGameMode* GameMode = GetWorld()->GetAuthGameMode<ABeatItGameMode>())
	{
		GameMode->RestartFight();
	}
}

void ABeatItPlayerCharacter::FaceDesiredDirection()
{
	if (!LastMoveInputWorld.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.f, LastMoveInputWorld.Rotation().Yaw, 0.f));
	}
}

// ---------------------------------------------------------------------------
// 스태미나
// ---------------------------------------------------------------------------

void ABeatItPlayerCharacter::NotifyStaminaSpent()
{
	LastStaminaSpendTime = GetWorld()->GetTimeSeconds();
}

void ABeatItPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RegenStamina(DeltaSeconds);
}

void ABeatItPlayerCharacter::RegenStamina(float DeltaSeconds)
{
	if (IsDead() || AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Action))
	{
		return;
	}
	if (GetWorld()->GetTimeSeconds() - LastStaminaSpendTime < StaminaRegenDelay)
	{
		return;
	}
	if (Attributes->GetStamina() < Attributes->GetMaxStamina())
	{
		AbilitySystem->ApplyModToAttribute(UBeatItAttributeSet::GetStaminaAttribute(), EGameplayModOp::Additive,
			StaminaRegenPerSecond * DeltaSeconds);
	}
}

void ABeatItPlayerCharacter::ResetForRetry()
{
	GetWorldTimerManager().ClearTimer(HitStunTimer);
	Super::ResetForRetry();
	LastMoveInputWorld = FVector::ZeroVector;
	LastStaminaSpendTime = -1000.0;
}

void ABeatItPlayerCharacter::OnDamaged(float Amount)
{
	// 피격: 진행 중 행동을 끊고 짧게 경직
	AbilitySystem->CancelAllAbilities();
	// 연속 피격에도 태그가 쌓이지 않도록 개수를 1로 고정
	AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Stagger, 1);

	BeatItAnim::FPlayParams Params;
	BeatItAnim::Play(this, HitReactAnimation, Params);

	GetWorldTimerManager().SetTimer(HitStunTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Stagger, 0);
	}), FMath::Max(0.01f, HitStunSeconds), false);
}
