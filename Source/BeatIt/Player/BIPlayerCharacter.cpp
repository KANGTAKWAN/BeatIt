#include "Player/BIPlayerCharacter.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Game/BIGameState.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GAS/Abilities/BIPlayerDanceAbility.h"
#include "GAS/BIAttributeSet.h"
#include "GAS/BIGameplayTags.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "TimerManager.h"
#include "InputActionValue.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	DEFINE_LOG_CATEGORY_STATIC(LogBIPlayerDance, Log, All);
	DEFINE_LOG_CATEGORY_STATIC(LogBIHitReaction, Log, All);
}

ABIPlayerCharacter::ABIPlayerCharacter()
{
	FireScale = 0.52f;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DanceAsset(
		TEXT("/Game/BeatIt/Jackson/AS_JacksonJustBeatIt.AS_JacksonJustBeatIt"));
	DanceAnimation = DanceAsset.Object;

	// 카메라만 마우스를 따라 돌고, 몸은 이동 방향으로 돈다.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 720.f, 0.f);
	Movement->MaxWalkSpeed = 750.f; // 엔진 기본 600보다 빠르게. 보스(350)와 거리를 벌리기 쉽다.

	SpringArmComponent = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArmComponent"));
	SpringArmComponent->SetupAttachment(RootComponent);
	SpringArmComponent->TargetArmLength = 450.f;
	SpringArmComponent->bUsePawnControlRotation = true; // 컨트롤러 회전(시점)을 따라 팔이 돈다.

	CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComponent"));
	CameraComponent->SetupAttachment(SpringArmComponent, USpringArmComponent::SocketName);
	CameraComponent->bUsePawnControlRotation = false;
}

#pragma region Lifecycle
void ABIPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (ABIGameState* State = GetWorld()->GetGameState<ABIGameState>())
	{
		State->OnMatchEnded.AddDynamic(this, &ABIPlayerCharacter::HandleMatchEnded);
	}
}

void ABIPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBIRhythmSubsystem* Rhythm = GetWorld()->GetSubsystem<UBIRhythmSubsystem>(); Rhythm && PendingDanceBeat)
	{
		Rhythm->CancelScheduledBeat(PendingDanceBeat);
	}
	AbilitySystem->CancelAbilityHandle(DanceAbilityHandle);
	Super::EndPlay(EndPlayReason);
}

void ABIPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	AddMappingContexts();
}

void ABIPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!DanceAction)
	{
		AddMappingContexts();
	}
	BindInputActions(CastChecked<UEnhancedInputComponent>(PlayerInputComponent));
}
#pragma endregion

#pragma region Camera & Input
void ABIPlayerCharacter::AddMappingContexts()
{
	// 로컬 플레이어가 조종할 때만 등록된다(AI 컨트롤러면 Cast 실패).
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			for (const UInputMappingContext* Context : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(Context, 0);
			}
			if (!DanceMappingContext)
			{
				DanceAction = NewObject<UInputAction>(this);
				DanceKey2Action = NewObject<UInputAction>(this);
				DanceKey3Action = NewObject<UInputAction>(this);
				DanceKey4Action = NewObject<UInputAction>(this);
				DanceMappingContext = NewObject<UInputMappingContext>(this);
				DanceMappingContext->MapKey(DanceAction, EKeys::One);
				DanceMappingContext->MapKey(DanceKey2Action, EKeys::Two);
				DanceMappingContext->MapKey(DanceKey3Action, EKeys::Three);
				DanceMappingContext->MapKey(DanceKey4Action, EKeys::Four);
			}
			Subsystem->AddMappingContext(DanceMappingContext, 0);
		}
	}
}

void ABIPlayerCharacter::BindInputActions(UEnhancedInputComponent* Input)
{
	if (DanceAction)
	{
		Input->BindAction(DanceAction, ETriggerEvent::Started, this, &ABIPlayerCharacter::PlayDanceFromStart);
		Input->BindAction(DanceKey2Action, ETriggerEvent::Started, this, &ABIPlayerCharacter::PlayDanceFromKey2);
		Input->BindAction(DanceKey3Action, ETriggerEvent::Started, this, &ABIPlayerCharacter::PlayDanceFromKey3);
		Input->BindAction(DanceKey4Action, ETriggerEvent::Started, this, &ABIPlayerCharacter::PlayDanceFromKey4);
	}
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABIPlayerCharacter::Move);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ABIPlayerCharacter::Look);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ABIPlayerCharacter::OnJumpPressed);
	Input->BindAction(AttackAction, ETriggerEvent::Started, this, &ABIPlayerCharacter::OnAttackPressed);
	Input->BindAction(HeavyAttackAction, ETriggerEvent::Started, this, &ABIPlayerCharacter::OnHeavyAttackPressed);
	Input->BindAction(DodgeAction, ETriggerEvent::Started, this, &ABIPlayerCharacter::OnDodgePressed);
	Input->BindAction(BlockAction, ETriggerEvent::Started, this, &ABIPlayerCharacter::OnBlockPressed);
	Input->BindAction(BlockAction, ETriggerEvent::Completed, this, &ABIPlayerCharacter::OnBlockReleased);
}

void ABIPlayerCharacter::Move(const FInputActionValue& Value)
{
	// X = 오른쪽, Y = 앞 (IMC_BeatIt의 Swizzle/Negate 설정 기준)
	const FVector2D Axis = Value.Get<FVector2D>();
	if (AbilitySystem->HasMatchingGameplayTag(BITags::State_Attacking))
	{
		return; // 공격 중에는 제자리에서 친다.
	}
	if (!Axis.IsNearlyZero())
	{
		StopDance();
	}

	// 카메라가 보는 방향 기준으로 이동한다(위아래 기울기는 무시).
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FRotationMatrix YawMatrix(YawRotation);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void ABIPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}
#pragma endregion

void ABIPlayerCharacter::PlayDanceFromStart()
{
	QueueDance(0.f);
}

void ABIPlayerCharacter::PlayDanceFromKey2()
{
	QueueDance(DanceKey2StartTime);
}

void ABIPlayerCharacter::PlayDanceFromKey3()
{
	QueueDance(DanceKey3StartTime);
}

void ABIPlayerCharacter::PlayDanceFromKey4()
{
	QueueDance(DanceKey4StartTime);
}

void ABIPlayerCharacter::QueueDance(float StartTime)
{
	UBIRhythmSubsystem* Rhythm = GetWorld()->GetSubsystem<UBIRhythmSubsystem>();
	if (!Rhythm || !DanceAnimation || Attributes->GetHealth() <= 0.f)
	{
		return;
	}

	const double CurrentBeat = Rhythm->GetCurrentBeat();
	if (CurrentBeat < 0.0)
	{
		return;
	}

	Rhythm->CancelScheduledBeat(PendingDanceBeat);
	const double TargetBeat = FMath::FloorToDouble(CurrentBeat) + 1.0;
	PendingDanceBeat = Rhythm->ScheduleAtBeat(TargetBeat,
		FBIBeatCallback::CreateUObject(this, &ABIPlayerCharacter::ActivateDanceAbility, StartTime));
	UE_LOG(LogBIPlayerDance, Verbose, TEXT("Dance queued for beat %.0f (input at %.3f)"), TargetBeat, CurrentBeat);
}

void ABIPlayerCharacter::ActivateDanceAbility(double CurrentBeat, float StartTime)
{
	PendingDanceBeat = 0;
	if (!IsLocallyControlled())
	{
		return;
	}

	FGameplayEventData Payload;
	Payload.EventTag = BITags::Event_Dance_Start;
	Payload.EventMagnitude = StartTime;
	UE_LOG(LogBIPlayerDance, Verbose, TEXT("Dance dispatch at beat %.3f"), CurrentBeat);
	AbilitySystem->HandleGameplayEvent(Payload.EventTag, &Payload);
}

#pragma region GAS
void ABIPlayerCharacter::InitAbilitySystem()
{
	Super::InitAbilitySystem();
	if (!DanceAbilityHandle.IsValid())
	{
		DanceAbilityHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(UBIPlayerDanceAbility::StaticClass()));
	}

	// 부여(Give) = "이 ASC가 이 Ability를 쓸 수 있다"고 등록. 실행은 입력이 들어올 때.
	if (JumpAbility)
	{
		JumpHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(JumpAbility));
	}
	if (AttackAbility)
	{
		AttackHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(AttackAbility));
	}
	if (HeavyAttackAbility)
	{
		HeavyAttackHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(HeavyAttackAbility));
	}
	if (DodgeAbility)
	{
		DodgeHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(DodgeAbility));
	}
	if (BlockAbility)
	{
		BlockHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(BlockAbility));
	}

	// 스태미나: 줄어들 때마다 회복을 잠시 멈추고, 처음엔 바로 회복 GE를 건다.
	AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBIAttributeSet::GetStaminaAttribute())
		.AddUObject(this, &ABIPlayerCharacter::HandleStaminaChanged);
	StartStaminaRegen();
}

void ABIPlayerCharacter::HandleStaminaChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue >= Data.OldValue)
	{
		return; // 회복으로 늘어난 경우
	}
	// 썼다 → 회복 GE를 빼고, StaminaRegenDelay 뒤에 다시 건다(연달아 쓰면 타이머가 처음부터 다시 돈다).
	if (StaminaRegenHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(StaminaRegenHandle);
		StaminaRegenHandle.Invalidate();
	}
	if (StaminaRegenDelay <= 0.f)
	{
		StartStaminaRegen(); // SetTimer는 0초면 타이머를 지우기만 하므로 바로 건다.
		return;
	}
	GetWorldTimerManager().SetTimer(StaminaRegenDelayTimer, this, &ABIPlayerCharacter::StartStaminaRegen, StaminaRegenDelay);
}

void ABIPlayerCharacter::StartStaminaRegen()
{
	if (!StaminaRegenEffect || StaminaRegenHandle.IsValid())
	{
		return;
	}
	const FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	StaminaRegenHandle = AbilitySystem->ApplyGameplayEffectToSelf(StaminaRegenEffect->GetDefaultObject<UGameplayEffect>(), 1.f, Context);
}

void ABIPlayerCharacter::StopDance()
{
	if (UBIRhythmSubsystem* Rhythm = GetWorld()->GetSubsystem<UBIRhythmSubsystem>(); Rhythm && PendingDanceBeat)
	{
		Rhythm->CancelScheduledBeat(PendingDanceBeat);
		PendingDanceBeat = 0;
	}
	if (const FGameplayAbilitySpec* Dance = AbilitySystem->FindAbilitySpecFromHandle(DanceAbilityHandle); Dance && Dance->IsActive())
	{
		AbilitySystem->CancelAbilityHandle(DanceAbilityHandle);
	}
}

void ABIPlayerCharacter::HandleMatchEnded(bool bPlayerWon)
{
	// 결과 화면이 입력을 UI로 가져가면 게임은 키를 뗀 것을 받지 못해 마지막 이동 입력이 계속 들어온다.
	// 캐릭터 입력을 끊어 경기 종료 뒤에는 움직이지 않게 한다.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}
	if (!bPlayerWon || !DanceAnimation)
	{
		return;
	}
	StopDance();
	AbilitySystem->CancelAllAbilities();
	GetCharacterMovement()->StopMovementImmediately();

	// 춤 Ability와 같은 메시(춤 애니메이션과 스켈레톤이 같은 메시)에서 재생한다. 회복은 없는 연출용 춤이다.
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(this);
	for (USkeletalMeshComponent* MeshComponent : Meshes)
	{
		const USkeletalMesh* Asset = MeshComponent->GetSkeletalMeshAsset();
		UAnimInstance* AnimInstance = MeshComponent->GetAnimInstance();
		if (!Asset || Asset->GetSkeleton() != DanceAnimation->GetSkeleton() || !AnimInstance)
		{
			continue;
		}
		if (UAnimMontage* Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(DanceAnimation, TEXT("DefaultSlot"), 0.2f, 0.2f))
		{
			const FName Section = Montage->GetSectionName(0);
			AnimInstance->Montage_SetNextSection(Section, Section, Montage);
		}
		return;
	}
}

void ABIPlayerCharacter::OnJumpPressed()
{
	StopDance();
	// 실행 조건(CanActivateAbility)은 Ability가 판단한다. 못 뛰면 false가 돌아올 뿐.
	AbilitySystem->TryActivateAbility(JumpHandle);
}

void ABIPlayerCharacter::OnAttackPressed()
{
	StopDance();
	// ① 공격 중이면: 실행 중인 공격 Ability가 이 이벤트를 받아 다음 타를 이어 붙인다(아니면 받는 쪽이 없어 무시).
	FGameplayEventData Payload;
	AbilitySystem->HandleGameplayEvent(BITags::Event_Attack_Input, &Payload);

	// ② 공격 중이 아니면: 1타 시작. 이미 실행 중이면 InstancedPerActor라 거부된다.
	//    강공격 중이면 Ability.Attack 태그 차단으로 거부된다.
	AbilitySystem->TryActivateAbility(AttackHandle);
}

void ABIPlayerCharacter::OnHeavyAttackPressed()
{
	StopDance();
	// 어떤 공격이든 실행 중이면 Ability.Attack 태그 차단으로 거부된다.
	AbilitySystem->TryActivateAbility(HeavyAttackHandle);
}

void ABIPlayerCharacter::OnDodgePressed()
{
	StopDance();
	// 공격 중(Ability.Dodge 차단)이거나 스태미나가 모자라면(Cost) 거부된다.
	AbilitySystem->TryActivateAbility(DodgeHandle);
}

void ABIPlayerCharacter::OnBlockPressed()
{
	StopDance();
	// 공격·회피 중(Ability.Block 차단)이면 거부된다. 그 동작이 끝난 뒤 막으려면 키를 다시 눌러야 한다.
	AbilitySystem->TryActivateAbility(BlockHandle);
}

void ABIPlayerCharacter::OnBlockReleased()
{
	// 막기는 스스로 끝나지 않으므로 키를 떼면 취소한다. 실행 중이 아니면(거부됐거나 가드 브레이크) 아무 일도 없다.
	AbilitySystem->CancelAbilityHandle(BlockHandle);
}
#pragma endregion

void ABIPlayerCharacter::PlayHitReaction(EBIHitReaction Reaction, TArray<int32>& UsedLightReactions)
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || AbilitySystem->HasMatchingGameplayTag(BITags::State_Blocking))
	{
		return;
	}

	UAnimMontage* Montage = nullptr;
	if (Reaction == EBIHitReaction::Heavy)
	{
		Montage = HeavyHitMontage;
	}
	else if (Reaction == EBIHitReaction::Light || Reaction == EBIHitReaction::Medium)
	{
		const bool bLight = Reaction == EBIHitReaction::Light;
		const auto& Pool = bLight ? LightHitMontages : MediumHitMontages;
		TArray<int32, TInlineAllocator<4>> Candidates;
		for (int32 Index = 0; Index < Pool.Num(); ++Index)
		{
			if (Pool[Index])
			{
				Candidates.Add(Index);
			}
		}
		if (Candidates.IsEmpty())
		{
			return;
		}
		if (bLight)
		{
			if (UsedLightReactions.Num() >= Candidates.Num())
			{
				UsedLightReactions.Reset();
			}
			Candidates.RemoveAll([&UsedLightReactions](int32 Index) { return UsedLightReactions.Contains(Index); });
		}
		const int32 Pick = Candidates[FMath::RandHelper(Candidates.Num())];
		Montage = Pool[Pick];
		if (bLight)
		{
			UsedLightReactions.Add(Pick);
		}
	}

	// 몽타주 에셋에 지정된 슬롯과 블렌드 설정을 사용한다.
	if (Montage && Anim->Montage_Play(Montage, 1.f, EMontagePlayReturnType::MontageLength, 0.f, false) > 0.f)
	{
		UE_LOG(LogBIHitReaction, Verbose, TEXT("Hit reaction %s on %s"), *Montage->GetName(), *GetName());
	}
}
