#include "Player/GA_PlayerDodge.h"

#include "Player/BeatItPlayerCharacter.h"
#include "GAS/BeatItGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Characters/BeatItAnimUtils.h"
#include "Animation/AnimSequenceBase.h"
#include "UObject/ConstructorHelpers.h"

UGA_PlayerDodge::UGA_PlayerDodge()
{
	StaminaCost = 20.f;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Dash(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash"));
	Animation = Dash.Object;
}

void UGA_PlayerDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ABeatItPlayerCharacter* Player = GetPlayer();
	if (!Player || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
		return;
	}

	FVector Direction = Player->GetDesiredMoveDirection();
	if (Direction.IsNearlyZero())
	{
		Direction = -Player->GetActorForwardVector(); // 입력 없으면 뒤로 스텝
	}
	Direction.Z = 0.f;
	Direction.Normalize();

	// 대시 모션이 앞으로 가는 동작이므로 회피 방향을 바라본다
	Player->SetActorRotation(FRotator(0.f, Direction.Rotation().Yaw, 0.f));

	BeatItAnim::FPlayParams Params;
	Params.PlayRate = AnimPlayRate;
	Params.BlendIn = 0.05f;
	BeatItAnim::Play(Player, Animation, Params);

	UAbilityTask_ApplyRootMotionConstantForce* Move = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Dodge"), Direction, Distance / MoveSeconds, MoveSeconds,
		/*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr,
		ERootMotionFinishVelocityMode::SetVelocity, FVector::ZeroVector, 0.f, /*bEnableGravity*/ true);
	Move->ReadyForActivation();

	StartTimer(InvulnStartSeconds, [this]() { SetInvulnerable(true); });
	StartTimer(InvulnEndSeconds, [this]() { SetInvulnerable(false); });
	StartTimer(MoveSeconds + RecoverySeconds, [this]() { FinishAbility(); });
}

void UGA_PlayerDodge::SetInvulnerable(bool bEnable)
{
	if (bInvulnerable == bEnable)
	{
		return;
	}
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		bInvulnerable = bEnable;
		if (bEnable)
		{
			ASC->AddLooseGameplayTag(BeatItTags::State_Dodge_Invulnerable);
		}
		else
		{
			ASC->RemoveLooseGameplayTag(BeatItTags::State_Dodge_Invulnerable);
		}
	}
}

void UGA_PlayerDodge::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	SetInvulnerable(false); // 취소돼도 무적이 남지 않게
	if (!bWasCancelled)
	{
		BeatItAnim::Stop(GetPlayer(), 0.2f);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
