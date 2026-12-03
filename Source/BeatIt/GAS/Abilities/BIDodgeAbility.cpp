#include "GAS/Abilities/BIDodgeAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Character.h"
#include "GAS/BIGameplayTags.h"

#pragma region GAS
UBIDodgeAbility::UBIDodgeAbility()
{
	// 캐릭터당 인스턴스 하나: 회피 중에 다시 누르면 거부된다(연타로 겹치지 않음).
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	SetAssetTags(FGameplayTagContainer(BITags::Ability_Dodge));
}

void UBIDodgeAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// 몽타주가 없으면 움직이지 못하므로 실행하지 않는다. 스태미나가 모자라도 여기서 막힌다.
	UAnimInstance* AnimInstance = ActorInfo->GetAnimInstance();
	if (!DodgeMontage || !AnimInstance || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	// 무적은 동작 전체가 아니라 앞부분만. Ability가 끝날 때 자동으로 빠지는 ActivationOwnedTags 대신
	// 직접 붙였다가 InvulnerableDuration 뒤에 뗀다.
	ActorInfo->AbilitySystemComponent->AddLooseGameplayTag(BITags::State_Invulnerable);
	bInvulnerable = true;
	UAbilityTask_WaitDelay* WaitInvulnerable = UAbilityTask_WaitDelay::WaitDelay(this, InvulnerableDuration);
	WaitInvulnerable->OnFinish.AddDynamic(this, &UBIDodgeAbility::RemoveInvulnerable);
	WaitInvulnerable->ReadyForActivation();

	FaceDodgeDirection();

	// PlayMontageAndWait 태스크를 쓰지 않고 직접 재생한다. 태스크는 블렌드 아웃이 "시작"될 때 루트모션 배율을 1로
	// 되돌리는데, 블렌드 아웃(실제 시간 0.25초)은 PlayRate가 높을수록 애니메이션의 더 큰 부분을 덮어
	// 그 구간이 원래 거리로 움직이기 때문. 여기서는 몽타주가 완전히 끝날 때(OnMontageEnded) 되돌린다.
	if (ActorInfo->AbilitySystemComponent->PlayMontage(this, ActivationInfo, DodgeMontage, PlayRate) <= 0.f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	FOnMontageEnded OnEnded = FOnMontageEnded::CreateUObject(this, &UBIDodgeAbility::OnMontageEnded);
	AnimInstance->Montage_SetEndDelegate(OnEnded, DodgeMontage);
	CastChecked<ACharacter>(ActorInfo->AvatarActor.Get())->SetAnimRootMotionTranslationScale(RootMotionScale);
}

void UBIDodgeAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	RemoveInvulnerable();
	if (ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get()))
	{
		Character->SetAnimRootMotionTranslationScale(1.f); // 다른 몽타주(공격 등)는 원래 거리로
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UBIDodgeAbility::RemoveInvulnerable()
{
	if (!bInvulnerable)
	{
		return;
	}
	GetAbilitySystemComponentFromActorInfo()->RemoveLooseGameplayTag(BITags::State_Invulnerable);
	bInvulnerable = false;
}
#pragma endregion

#pragma region Animation
void UBIDodgeAbility::FaceDodgeDirection() const
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character)
	{
		return;
	}
	// 지난 프레임의 이동 입력(카메라 기준으로 이미 변환된 월드 방향). 입력이 없으면 지금 방향 그대로.
	const FVector Direction = Character->GetLastMovementInputVector().GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		Character->SetActorRotation(Direction.Rotation());
	}
}

void UBIDodgeAbility::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/bInterrupted);
}
#pragma endregion
