#include "Characters/BeatItCharacterBase.h"

#include "Characters/BeatItAnimUtils.h"
#include "AbilitySystemComponent.h"
#include "GAS/BeatItAttributeSet.h"
#include "GAS/BeatItGameplayTags.h"
#include "BeatItGameMode.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "UObject/ConstructorHelpers.h"

ABeatItCharacterBase::ABeatItCharacterBase()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UBeatItAttributeSet>(TEXT("Attributes"));

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> DeathAnim(
		TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01"));
	DeathAnimation = DeathAnim.Object;
}

void ABeatItCharacterBase::SetupMannequin(float Scale)
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MannyMesh(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> UnarmedAnim(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));

	GetCapsuleComponent()->InitCapsuleSize(42.f * Scale, 96.f * Scale);

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MannyMesh.Succeeded())
	{
		MeshComp->SetSkeletalMeshAsset(MannyMesh.Object);
	}
	if (UnarmedAnim.Succeeded())
	{
		MeshComp->SetAnimInstanceClass(UnarmedAnim.Class);
	}
	MeshComp->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f * Scale), FRotator(0.f, -90.f, 0.f));
	MeshComp->SetRelativeScale3D(FVector(Scale));
	MeshComp->SetCollisionProfileName(TEXT("CharacterMesh"));
}

void ABeatItCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitAbilityActorInfo();
}

void ABeatItCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	InitAbilityActorInfo();

	SpawnTransform = GetActorTransform();

	AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBeatItAttributeSet::GetHealthAttribute())
		.AddUObject(this, &ABeatItCharacterBase::HandleHealthChanged);
}

void ABeatItCharacterBase::InitAbilityActorInfo()
{
	if (AbilitySystem)
	{
		AbilitySystem->InitAbilityActorInfo(this, this);
	}
}

bool ABeatItCharacterBase::IsDead() const
{
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Dead);
}

void ABeatItCharacterBase::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (IsDead())
	{
		return;
	}
	if (Data.NewValue <= 0.f)
	{
		OnDeath();
	}
	else if (Data.NewValue < Data.OldValue)
	{
		OnDamaged(Data.OldValue - Data.NewValue);
	}
}

void ABeatItCharacterBase::OnDeath()
{
	AbilitySystem->AddLooseGameplayTag(BeatItTags::State_Dead);
	AbilitySystem->CancelAllAbilities();
	GetCharacterMovement()->StopMovementImmediately();

	BeatItAnim::FPlayParams Params;
	Params.bHoldLastFrame = true;
	BeatItAnim::Play(this, DeathAnimation, Params);

	if (ABeatItGameMode* GameMode = GetWorld()->GetAuthGameMode<ABeatItGameMode>())
	{
		GameMode->HandleCharacterDied(this);
	}
}

void ABeatItCharacterBase::ResetForRetry()
{
	AbilitySystem->CancelAllAbilities();
	AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Dead, 0);
	AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Stagger, 0);
	AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Dodge_Invulnerable, 0);

	AbilitySystem->SetNumericAttributeBase(UBeatItAttributeSet::GetHealthAttribute(), Attributes->GetMaxHealth());
	AbilitySystem->SetNumericAttributeBase(UBeatItAttributeSet::GetStaminaAttribute(), Attributes->GetMaxStamina());
	AbilitySystem->SetNumericAttributeBase(UBeatItAttributeSet::GetPoiseAttribute(), Attributes->GetMaxPoise());

	BeatItAnim::Stop(this, 0.f);

	GetCharacterMovement()->StopMovementImmediately();
	SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* PC = GetController())
	{
		PC->SetControlRotation(SpawnTransform.Rotator());
	}
}
