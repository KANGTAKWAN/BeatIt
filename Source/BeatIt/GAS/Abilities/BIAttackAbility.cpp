#include "GAS/Abilities/BIAttackAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/BICharacterBase.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/BIGameplayTags.h"

#pragma region GAS
UBIAttackAbility::UBIAttackAbility()
{
	// 캐릭터당 인스턴스 하나. 실행 중에 다시 TryActivate하면 거부된다(겹쳐 실행 방지).
	// 엔진 기본값(InstancedPerExecution)은 실행마다 새 인스턴스라 공격이 겹쳐 돈다.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// 약·강 공격이 같은 태그를 갖고, 실행 중에는 그 태그의 다른 Ability를 막는다.
	// → 약공격 중 우클릭(강공격), 강공격 중 좌클릭(약공격)은 무시된다. 회피·막기도 공격 중에는 막는다.
	SetAssetTags(FGameplayTagContainer(BITags::Ability_Attack));
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Attack);
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Dodge);
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Block);

	// 공격하는 동안에는 제자리에서 친다(이동 입력 무시).
	ActivationOwnedTags.AddTag(BITags::State_Attacking);
}

void UBIAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!AttackMontage || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	// 인스턴스를 재사용하므로 지난 실행의 예약을 지운다.
	PendingSection = NAME_None;

	// 달리던 관성을 없애 제자리에서 친다. 공중 공격은 낙하를 막지 않도록 땅 위에서만.
	if (const ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
		Character && Character->GetCharacterMovement()->IsMovingOnGround())
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	// AbilityTask = Ability 안에서 "무언가를 기다리는" 비동기 작업. Ability가 끝나면 함께 정리된다.
	// 이벤트 대기는 몽타주보다 먼저 걸어 둬야 첫 프레임 노티파이도 놓치지 않는다.
	// (AddDynamic은 함수 "이름"으로 바인딩하는 매크로라 람다로 감싸지 않고 하나씩 쓴다.)
	UAbilityTask_WaitGameplayEvent* WaitHit =
		UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, BITags::Event_Attack_Hit);
	WaitHit->EventReceived.AddDynamic(this, &UBIAttackAbility::OnHitEvent);
	WaitHit->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* WaitInput =
		UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, BITags::Event_Attack_Input);
	WaitInput->EventReceived.AddDynamic(this, &UBIAttackAbility::OnComboInput);
	WaitInput->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* WaitNext =
		UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, BITags::Event_Attack_Next);
	WaitNext->EventReceived.AddDynamic(this, &UBIAttackAbility::OnComboTransition);
	WaitNext->ReadyForActivation();

	// 몽타주 재생(첫 섹션부터), 끝나면 종료
	UAbilityTask_PlayMontageAndWait* PlayMontage =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, AttackMontage);
	PlayMontage->OnCompleted.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->OnBlendOut.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->OnInterrupted.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->OnCancelled.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->ReadyForActivation();
}

void UBIAttackAbility::OnHitEvent(FGameplayEventData Payload)
{
	// 판정(누가 맞았나)과 피해(맞은 대상에게 무엇을 하나)를 나눈다.
	const TArray<AActor*> Targets = FindHitTargets();
	const ABICharacterBase* Attacker = Cast<ABICharacterBase>(GetAvatarActorFromActorInfo());
	for (AActor* Target : Targets)
	{
		// 무적(보스 등장 연출 등)이면 맞은 것으로 치지 않는다: 피해도 적중음도 없다.
		const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
		if (TargetASC && TargetASC->HasMatchingGameplayTag(BITags::State_Invulnerable))
		{
			continue;
		}
		ApplyDamage(Target);
		if (Attacker)
		{
			Attacker->PlaySlotSound(&UBISoundSlots::Hit, Target->GetActorLocation());
		}
	}
}

TArray<AActor*> UBIAttackAbility::FindHitTargets() const
{
	TArray<AActor*> Targets;
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (!World)
	{
		return Targets;
	}

	// 캐릭터 앞쪽 박스 범위 안의 Pawn을 모은다(자기 자신 제외).
	// 박스는 Yaw만 따라 돌린다(Pitch/Roll이 섞여도 바닥과 평행하게 유지).
	const FQuat BoxRotation = FRotator(0.f, Avatar->GetActorRotation().Yaw, 0.f).Quaternion();
	const FVector Center = Avatar->GetActorLocation() + BoxRotation.GetForwardVector() * HitForwardOffset;
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BIAttackHit), /*bTraceComplex=*/false, Avatar);
	World->OverlapMultiByObjectType(Overlaps, Center, BoxRotation,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(HitBoxExtent), Params);

	// 오버랩 결과는 컴포넌트 단위라 캡슐·메시가 둘 다 걸리면 같은 액터가 두 번 나온다. 액터 단위로 한 번씩만 담는다.
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (AActor* Target = Overlap.GetActor())
		{
			Targets.AddUnique(Target);
		}
	}
	return Targets;
}

void UBIAttackAbility::ApplyDamage(AActor* Target) const
{
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!DamageEffect || !SourceASC || !TargetASC)
	{
		return; // 피해 GE 미지정, 또는 ASC가 없어 피해를 받을 수 없는 대상
	}
	// Spec = GE + 이번 적용에만 쓰는 값. 피해량은 음수로 넘겨 Health에 더한다(Add).
	FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffect, GetAbilityLevel());
	Spec.Data->SetSetByCallerMagnitude(BITags::Data_Damage, -Damage);
	SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
}

void UBIAttackAbility::OnComboInput(FGameplayEventData Payload)
{
	// 예약만 한다. 실제로 넘어가는 시점은 몽타주의 Next 노티파이가 정한다.
	const UAnimInstance* AnimInstance = GetAnimInstance();
	if (!AnimInstance || !PendingSection.IsNone())
	{
		return; // 이번 타에서 이미 예약함
	}
	// 이미 블렌드 아웃 중이면 활성 인스턴스가 없어 섹션 이름이 None → INDEX_NONE.
	const int32 CurrentIndex = AttackMontage->GetSectionIndex(AnimInstance->Montage_GetCurrentSection(AttackMontage));
	if (CurrentIndex == INDEX_NONE || CurrentIndex + 1 >= AttackMontage->GetNumSections())
	{
		return; // 마지막 타
	}
	PendingSection = AttackMontage->GetSectionName(CurrentIndex + 1);
}

void UBIAttackAbility::OnComboTransition(FGameplayEventData Payload)
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	if (!AnimInstance || PendingSection.IsNone())
	{
		return; // 예약 없음: 섹션 끝까지 재생되고 몽타주가 끝난다.
	}
	// 첫 타의 비용은 CommitAbility(ActivateAbility)에서 냈다. 이어지는 타마다 비용(Cost GE)을 다시 낸다.
	// 부족하면 넘어가지 않고 지금 타로 끝낸다. 실제로 넘어가는 이 순간에 내야 헛돈이 빠지지 않는다.
	if (!CommitAbilityCost(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
	{
		PendingSection = NAME_None;
		return;
	}
	// 점프 직전 자세를 기억했다가 ComboBlendTime 동안 새 자세로 서서히 수렴시킨다.
	// AnimBP의 Inertialization 노드가 이 요청을 처리한다(노드가 없으면 그냥 툭 바뀐다).
	AnimInstance->RequestSlotGroupInertialization(AttackMontage->GetGroupName(), ComboBlendTime);
	AnimInstance->Montage_JumpToSection(PendingSection, AttackMontage);
	PendingSection = NAME_None;
}

void UBIAttackAbility::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}
#pragma endregion

#pragma region Animation
UAnimInstance* UBIAttackAbility::GetAnimInstance() const
{
	return CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
}
#pragma endregion
