#include "GAS/Abilities/BIDodgeAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Character.h"
#include "GAS/BIGameplayTags.h"

#pragma region GAS
UBIDodgeAbility::UBIDodgeAbility()
{
	// 캐릭터당 인스턴스 하나: 회피 중에 다시 누르면 거부된다(연타로 겹치지 않음).
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	SetAssetTags(FGameplayTagContainer(BITags::Ability_Dodge));

	// 회피 중에는 공격(약·강 공통 태그)과 막기를 막는다. 반대 방향(공격 중 회피 금지)은 공격 Ability가 막는다.
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Attack);
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Block);

	// 막기 중에 회피하면 막기를 풀고 회피한다.
	CancelAbilitiesWithTag.AddTag(BITags::Ability_Block);

	// 무적: Ability가 실행 중인 동안 이 태그가 붙고, 끝나면(취소돼도) GAS가 자동으로 뗀다.
	ActivationOwnedTags.AddTag(BITags::State_Invulnerable);
}

void UBIDodgeAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// 몽타주가 없으면 움직이지 못하므로 실행하지 않는다. 스태미나가 모자라도 여기서 막힌다.
	if (!DodgeMontage || !ActorInfo->GetAnimInstance() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	FaceDodgeDirection();

	// 태스크가 재생 시작 때 RootMotionScale을 적용한다. bStopWhenAbilityEnds: Ability가 먼저 끝나면 몽타주도 멈춘다.
	// Ability는 블렌드 아웃이 아니라 몽타주가 완전히 끝날 때(OnCompleted) 끝낸다 → 무적·재회피 금지가 동작 끝까지 유지된다.
	UAbilityTask_PlayMontageAndWait* PlayMontage = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, DodgeMontage, PlayRate, /*StartSection=*/NAME_None,
		/*bStopWhenAbilityEnds=*/true, /*AnimRootMotionTranslationScale=*/RootMotionScale);
	PlayMontage->OnBlendOut.AddDynamic(this, &UBIDodgeAbility::OnMontageBlendOut);
	PlayMontage->OnCompleted.AddDynamic(this, &UBIDodgeAbility::OnMontageCompleted);
	PlayMontage->OnInterrupted.AddDynamic(this, &UBIDodgeAbility::OnMontageInterrupted);
	PlayMontage->OnCancelled.AddDynamic(this, &UBIDodgeAbility::OnMontageInterrupted);
	PlayMontage->ReadyForActivation();
}

void UBIDodgeAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get()))
	{
		Character->SetAnimRootMotionTranslationScale(1.f); // 다른 몽타주(공격 등)는 원래 거리로
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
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

void UBIDodgeAbility::OnMontageBlendOut()
{
	// 태스크의 OnMontageBlendingOut은 "배율을 1로 리셋 → OnBlendOut 브로드캐스트" 순서로 같은 호출 안에서 실행된다.
	// 그래서 여기서 다시 적용하면 1배로 움직이는 프레임 없이 블렌드 아웃 구간도 RootMotionScale로 움직인다.
	// 주의: 이 순서는 엔진 구현(UE 5.8 AbilityTask_PlayMontageAndWait.cpp)에 기대는 것. 엔진을 올리면 거리를 다시 확인할 것.
	// 1로 되돌리는 것은 몽타주가 완전히 끝난 뒤 EndAbility가 한다.
	if (ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		Character->SetAnimRootMotionTranslationScale(RootMotionScale);
	}
}

void UBIDodgeAbility::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UBIDodgeAbility::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
}
#pragma endregion
