#include "Character/BICharacterBase.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Particles/ParticleSystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "Game/BIGameMode.h"
#include "GAS/BIAttributeSet.h"

DEFINE_LOG_CATEGORY_STATIC(LogBICharacter, Log, All);

ABICharacterBase::ABICharacterBase()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UBIAttributeSet>(TEXT("Attributes"));

	static ConstructorHelpers::FObjectFinder<UParticleSystem> Fire(TEXT("/Game/BeatIt/FX/P_Fire.P_Fire"));
	FireSystem = Fire.Object;
	for (FName Bone : { FName("spine_03"), FName("pelvis"), FName("upperarm_l"), FName("upperarm_r"),
		FName("hand_l"), FName("hand_r"), FName("thigh_l"), FName("thigh_r") })
	{
		FBIFireAttachment& Point = FireAttachments.AddDefaulted_GetRef();
		Point.Bone = Bone;
		Point.Size = FireAttachments.Num() <= 2 ? 1.15f : 0.82f;
	}
}

#pragma region Lifecycle
void ABICharacterBase::BeginPlay()
{
	Super::BeginPlay();
	BindHealthChanged();
	PrepareRollFire();
}

void ABICharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitAbilitySystem();
}
#pragma endregion

#pragma region GAS
void ABICharacterBase::InitAbilitySystem()
{
	// Owner(수치의 주인)와 Avatar(월드에서 움직이는 몸)가 모두 이 캐릭터.
	AbilitySystem->InitAbilityActorInfo(this, this);

	if (!InitStatsEffect)
	{
		UE_LOG(LogBICharacter, Warning, TEXT("%s: InitStatsEffect가 비어 있어 체력이 0으로 시작함 (BP에서 지정)"), *GetName());
		return;
	}
	const FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	AbilitySystem->ApplyGameplayEffectToSelf(InitStatsEffect->GetDefaultObject<UGameplayEffect>(), 1.f, Context);
}

void ABICharacterBase::BindHealthChanged()
{
	AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBIAttributeSet::GetHealthAttribute())
		.AddUObject(this, &ABICharacterBase::HandleHealthChanged);
}

void ABICharacterBase::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue > 0.f || bDead)
	{
		return;
	}
	bDead = true;
	// 경기 종료를 먼저 알려 AI·공격이 정리된 뒤에 사망 애니메이션을 건다(정리 과정이 몽타주를 멈추지 않게).
	if (ABIGameMode* GameMode = GetWorld()->GetAuthGameMode<ABIGameMode>())
	{
		GameMode->ReportDeath(this);
	}
	Die();
}
#pragma endregion

#pragma region Death
void ABICharacterBase::Die()
{
	AbilitySystem->CancelAllAbilities();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	// 쓰러진 몸에 상대가 막히지 않게 한다(바닥과의 충돌은 유지).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!DeathAnimation || !AnimInstance)
	{
		return;
	}
	UAnimMontage* Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(DeathAnimation, TEXT("DefaultSlot"), 0.1f, 0.f);
	if (!Montage)
	{
		return;
	}
	// 재생 전에 꺼야 적용된다. 끝나도 기본 자세로 돌아가지 않고 마지막 프레임(쓰러진 자세)에 머문다.
	Montage->bEnableAutoBlendOut = false;
	AnimInstance->StopAllMontages(0.1f);
	AnimInstance->Montage_Play(Montage);
}
#pragma endregion

// 중첩된 피해 예약이 모두 끝나야 불을 끈다.
struct FBIRollFire
{
	TArray<TWeakObjectPtr<UParticleSystemComponent>> Components;

	~FBIRollFire()
	{
		for (const auto& Flame : Components)
		{
			if (Flame.IsValid())
			{
				Flame->DeactivateSystem();
				Flame->SetHiddenInGame(true);
			}
		}
	}
};

#if WITH_EDITOR
void ABICharacterBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (!GetWorld() || GetWorld()->IsGameWorld())
	{
		return;
	}

	// 속성을 수정하거나 BP를 재구성할 때 이전 미리보기가 남지 않도록 한다.
	for (const auto& Flame : Flames)
	{
		if (Flame.IsValid())
		{
			Flame->DestroyComponent();
		}
	}
	Flames.Reset();
	if (bPreviewRollFire)
	{
		PrepareRollFire(true);
	}
}
#endif

void ABICharacterBase::PrepareRollFire(bool bPreview)
{
	if (GetNetMode() == NM_DedicatedServer || !FireSystem || !GetMesh() || FireScale <= 0.f)
	{
		return;
	}
	for (const FBIFireAttachment& Point : FireAttachments)
	{
		if (Point.Size <= 0.f)
		{
			continue;
		}
		if (!GetMesh()->DoesSocketExist(Point.Bone))
		{
			UE_LOG(LogBICharacter, Warning, TEXT("RollFire %s missing bone/socket %s"), *GetName(), *Point.Bone.ToString());
			continue;
		}
		auto* Flame = NewObject<UParticleSystemComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
#if WITH_EDITOR
		if (bPreview)
		{
			Flame->bIsEditorOnly = true;
			Flame->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		}
#endif
		Flame->SetupAttachment(GetMesh(), Point.Bone);
		Flame->SetAbsolute(false, true, true);
		Flame->SetRelativeLocation(Point.Offset);
		Flame->SetHiddenInGame(!bPreview);
		Flame->SetCanEverAffectNavigation(false);
		Flame->SetAutoActivate(bPreview);
		Flame->SetTemplate(FireSystem);
		Flame->SetRelativeScale3D(FVector(GetSimpleCollisionHalfHeight() * FireScale * Point.Size / 200.f));
		Flame->RegisterComponent();
		Flames.Add(Flame);
	}
	if (bPreview)
	{
		return;
	}
	UE_LOG(LogBICharacter, Log, TEXT("RollFire prepared %s: %d components"),
		*GetName(), Flames.Num());
}

TSharedPtr<FBIRollFire> ABICharacterBase::ShowRollFire()
{
	if (auto Existing = ActiveFire.Pin())
	{
		return Existing;
	}
	auto Fire = MakeShared<FBIRollFire>();
	for (const auto& Flame : Flames)
	{
		if (Flame.IsValid() && Flame->IsRegistered())
		{
			Flame->SetHiddenInGame(false);
			Flame->ActivateSystem(true);
			Fire->Components.Add(Flame);
		}
	}
	ActiveFire = Fire;
	UE_LOG(LogBICharacter, Log, TEXT("RollFire started %s: %d components, system=%s"),
		*GetName(), Fire->Components.Num(), *GetNameSafe(FireSystem.Get()));
	return Fire;
}

bool ABICharacterBase::AcceptSoundNotify(EBIAnimationSound Slot)
{
	if (Slot == EBIAnimationSound::Footsteps || Slot == EBIAnimationSound::BossFootsteps)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (!GetCharacterMovement()->IsMovingOnGround() || GetVelocity().IsNearlyZero() || Now - LastFootstepTime < 0.1)
		{
			return false;
		}
		LastFootstepTime = Now;
	}
	return true;
}

void ABICharacterBase::PlaySlotSound(TObjectPtr<USoundBase> UBISoundSlots::* Slot, const FVector& Location) const
{
	if (SoundSlots && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SoundSlots->*Slot, Location);
	}
}
