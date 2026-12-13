#include "Character/BICharacterBase.h"

#include "AbilitySystemComponent.h"
#include "Audio/BISoundSlots.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "Game/BIGameMode.h"
#include "GAS/BIAttributeSet.h"

DEFINE_LOG_CATEGORY_STATIC(LogBICharacter, Log, All);

ABICharacterBase::ABICharacterBase()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UBIAttributeSet>(TEXT("Attributes"));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Fire(TEXT("/Game/BeatIt/FX/M_BIRollFire.M_BIRollFire"));
	FireMaterial = Fire.Object;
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
	if (Data.NewValue > 0.f)
	{
		return;
	}
	// 이미 경기가 끝났으면 GameMode가 무시하므로 중복 호출을 따로 막지 않는다.
	// 플레이어가 죽으면 패배, 그 외(허수아비)가 죽으면 승리 — 판정은 GameMode::ReportDeath.
	if (ABIGameMode* GameMode = GetWorld()->GetAuthGameMode<ABIGameMode>())
	{
		GameMode->ReportDeath(this);
	}
}
#pragma endregion

// 중첩된 피해 예약이 모두 끝나야 불을 끈다.
struct FBIRollFire
{
	TArray<TWeakObjectPtr<UMaterialBillboardComponent>> Components;

	~FBIRollFire()
	{
		for (const auto& Flame : Components)
		{
			if (Flame.IsValid())
			{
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
	if (GetNetMode() == NM_DedicatedServer || !FireMaterial || !GetMesh() || FireScale <= 0.f)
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
		auto* Flame = NewObject<UMaterialBillboardComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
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
		auto* Material = UMaterialInstanceDynamic::Create(FireMaterial, Flame);
		Material->SetScalarParameterValue(TEXT("Phase"), Flames.Num() * 3.71f);
		const float Size = GetSimpleCollisionHalfHeight() * FireScale * Point.Size;
		Flame->AddElement(Material, nullptr, false, Size * 0.65f, Size, nullptr);
		Flame->RegisterComponent();
		Flames.Add(Flame);
	}
	if (bPreview)
	{
		return;
	}
	UE_LOG(LogBICharacter, Log, TEXT("RollFire prepared %s: %d components, compiling=%d"),
		*GetName(), Flames.Num(), FireMaterial->IsCompiling());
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
			Fire->Components.Add(Flame);
		}
	}
	ActiveFire = Fire;
	UE_LOG(LogBICharacter, Log, TEXT("RollFire started %s: %d components, material=%s, compiling=%d"),
		*GetName(), Fire->Components.Num(), *GetNameSafe(FireMaterial.Get()), FireMaterial && FireMaterial->IsCompiling());
	return Fire;
}

bool ABICharacterBase::AcceptSoundNotify(EBIAnimationSound Slot, int32 MontageInstanceID)
{
	if (Slot == EBIAnimationSound::FinsOpen && MontageInstanceID != INDEX_NONE)
	{
		// 지느러미를 펼친 채 유지하는 루프에서 첫 회만 재생한다.
		if (LastFinsSoundMontage == MontageInstanceID)
		{
			return false;
		}
		LastFinsSoundMontage = MontageInstanceID;
	}
	if (Slot == EBIAnimationSound::Footsteps)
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
