#include "Character/BICharacterBase.h"

#include "AbilitySystemComponent.h"
#include "Game/BIGameMode.h"
#include "GAS/BIAttributeSet.h"

DEFINE_LOG_CATEGORY_STATIC(LogBICharacter, Log, All);

ABICharacterBase::ABICharacterBase()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UBIAttributeSet>(TEXT("Attributes"));
}

#pragma region Lifecycle
void ABICharacterBase::BeginPlay()
{
	Super::BeginPlay();
	BindHealthChanged();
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
