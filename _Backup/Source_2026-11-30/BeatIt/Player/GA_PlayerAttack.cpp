#include "Player/GA_PlayerAttack.h"

#include "Player/BeatItPlayerCharacter.h"
#include "Characters/BeatItAnimUtils.h"
#include "GAS/BeatItCombat.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayerAttack, Log, All);

UGA_PlayerAttack::UGA_PlayerAttack()
{
	StaminaCost = 15.f;

	// 빠른 주먹: MM_Attack_01, 타격 노티파이 0.467s → 1.5배속이면 선딜 약 0.31s
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Jab(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
	Animation = Jab.Object;
	AnimPlayRate = 1.5f;
	AnimHitTime = 0.467f;
	ActiveSeconds = 0.08f;
	RecoverySeconds = 0.22f;
}

UGA_PlayerHeavyAttack::UGA_PlayerHeavyAttack()
{
	AttackName = TEXT("SpinKick");
	StaminaCost = 30.f;
	ActiveSeconds = 0.15f;
	RecoverySeconds = 0.5f;
	ForwardDistance = 40.f;
	Radius = 140.f;
	HealthDamage = 15.f;
	PoiseDamage = 35.f;

	// 회전 공격: MM_ChargedAttack, 타격 1.161s. 차지 구간(0~0.5s)은 건너뛴다 → 선딜 약 0.55s
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Spin(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack"));
	Animation = Spin.Object;
	AnimPlayRate = 1.2f;
	AnimStartTime = 0.5f;
	AnimHitTime = 1.161f;
}

float UGA_PlayerAttack::GetWindupSeconds() const
{
	if (Animation && AnimHitTime > AnimStartTime)
	{
		return (AnimHitTime - AnimStartTime) / FMath::Max(0.05f, AnimPlayRate);
	}
	return WindupSeconds;
}

void UGA_PlayerAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
		return;
	}

	if (ABeatItPlayerCharacter* Player = GetPlayer())
	{
		Player->FaceDesiredDirection();

		BeatItAnim::FPlayParams Params;
		Params.PlayRate = AnimPlayRate;
		Params.StartTime = AnimStartTime;
		BeatItAnim::Play(Player, Animation, Params);
	}

	StartTimer(GetWindupSeconds(), [this]()
	{
		PerformHit();
		StartTimer(ActiveSeconds + RecoverySeconds, [this]() { FinishAbility(); });
	});
}

void UGA_PlayerAttack::PerformHit()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!Avatar || !SourceASC)
	{
		return;
	}

	const FVector Center = Avatar->GetActorLocation() + Avatar->GetActorForwardVector() * ForwardDistance;

	TArray<UAbilitySystemComponent*> Targets;
	BeatItCombat::FindTargetsInSphere(Avatar, Center, Radius, Targets);

	bool bAnyHit = false;
	for (UAbilitySystemComponent* Target : Targets)
	{
		if (BeatItCombat::ApplyHit(SourceASC, Target, HealthDamage, PoiseDamage, HitEffect) == BeatItCombat::EHitResult::Hit)
		{
			bAnyHit = true;
			UE_LOG(LogPlayerAttack, Log, TEXT("[%s] %s 적중 (체력 -%.0f, 자세 -%.0f)"),
				*AttackName.ToString(), *GetNameSafe(Target->GetAvatarActor()), HealthDamage, PoiseDamage);
		}
	}

	if (BeatItCombat::ShouldDrawHitboxes())
	{
		DrawDebugSphere(Avatar->GetWorld(), Center, Radius, 12, bAnyHit ? FColor::Cyan : FColor::Blue, false, FMath::Max(ActiveSeconds, 0.1f), 0, 2.f);
	}
}

void UGA_PlayerAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// 정상 종료 시 남은 모션(후딜 꼬리)은 블렌드 아웃으로 정리, 취소 시엔 다음 모션(피격 등)이 덮어쓴다
	if (!bWasCancelled)
	{
		BeatItAnim::Stop(GetPlayer(), 0.25f);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
