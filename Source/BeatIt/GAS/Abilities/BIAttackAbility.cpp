#include "GAS/Abilities/BIAttackAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GAS/BIGameplayTags.h"

#pragma region GAS
UBIAttackAbility::UBIAttackAbility()
{
	// 캐릭터당 인스턴스 하나. 실행 중에 다시 TryActivate하면 거부된다(겹쳐 실행 방지).
	// 엔진 기본값(InstancedPerExecution)은 실행마다 새 인스턴스라 공격이 겹쳐 돈다.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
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

	// 몽타주 재생(첫 섹션부터), 끝나면 종료
	UAbilityTask_PlayMontageAndWait* PlayMontage =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, AttackMontage);
	PlayMontage->OnCompleted.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->OnBlendOut.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->OnInterrupted.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->OnCancelled.AddDynamic(this, &UBIAttackAbility::OnMontageFinished);
	PlayMontage->ReadyForActivation();

	UnlinkSections();
}

void UBIAttackAbility::OnHitEvent(FGameplayEventData Payload)
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	// 캐릭터 앞쪽 구 범위 안의 Pawn을 모은다(자기 자신 제외).
	const FVector Center = Avatar->GetActorLocation() + Avatar->GetActorForwardVector() * HitForwardOffset;
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BIAttackHit), /*bTraceComplex=*/false, Avatar);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(HitRadius), Params);

	// 판정 범위 확인용(Shipping 빌드에서는 자동으로 빠진다).
	DrawDebugSphere(World, Center, HitRadius, 16, Overlaps.IsEmpty() ? FColor::White : FColor::Red, false, 1.f);

	if (!DamageEffect)
	{
		return;
	}
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	TSet<const AActor*> AlreadyHit; // 캡슐·메시가 둘 다 걸려도 한 번만 때린다.
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AActor* Target = Overlap.GetActor();
		if (!Target || AlreadyHit.Contains(Target))
		{
			continue;
		}
		AlreadyHit.Add(Target);

		UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
		if (!TargetASC)
		{
			continue;
		}
		// Spec = GE + 이번 적용에만 쓰는 값. 피해량은 음수로 넘겨 Health에 더한다(Add).
		FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffect, GetAbilityLevel());
		Spec.Data->SetSetByCallerMagnitude(BITags::Data_Damage, -Damage);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
	}
}

void UBIAttackAbility::OnComboInput(FGameplayEventData Payload)
{
	if (!ReserveNextSection())
	{
		return;
	}
	// 회수 동작 도중(현재 섹션 끝 - ComboBlendTime)까지 기다렸다가 넘어간다.
	// WaitDelay도 AbilityTask라 기다리는 중에 Ability가 끝나면 함께 정리된다.
	const float Delay = GetSecondsUntilComboBlend();
	if (Delay <= 0.f)
	{
		GoToPendingSection();
		return;
	}
	UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
	Wait->OnFinish.AddDynamic(this, &UBIAttackAbility::GoToPendingSection);
	Wait->ReadyForActivation();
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

void UBIAttackAbility::UnlinkSections() const
{
	// 몽타주 에디터는 섹션을 기본으로 줄줄이 이어 둔다(Attack1 → Attack2 → …).
	// 그대로 두면 한 번만 눌러도 끝까지 재생되므로, 재생 중인 인스턴스에서 연결을 끊는다.
	UAnimInstance* AnimInstance = GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}
	for (int32 Index = 0; Index < AttackMontage->GetNumSections(); ++Index)
	{
		AnimInstance->Montage_SetNextSection(AttackMontage->GetSectionName(Index), NAME_None, AttackMontage);
	}
}

bool UBIAttackAbility::ReserveNextSection()
{
	const UAnimInstance* AnimInstance = GetAnimInstance();
	if (!AnimInstance || !PendingSection.IsNone())
	{
		return false; // 이번 타에서 이미 예약함
	}
	// 이미 블렌드 아웃 중이면 활성 인스턴스가 없어 섹션 이름이 None → INDEX_NONE.
	const int32 CurrentIndex = AttackMontage->GetSectionIndex(AnimInstance->Montage_GetCurrentSection(AttackMontage));
	if (CurrentIndex == INDEX_NONE || CurrentIndex + 1 >= AttackMontage->GetNumSections())
	{
		return false; // 마지막 타
	}
	PendingSection = AttackMontage->GetSectionName(CurrentIndex + 1);
	return true;
}

float UBIAttackAbility::GetSecondsUntilComboBlend() const
{
	const UAnimInstance* AnimInstance = GetAnimInstance();
	if (!AnimInstance)
	{
		return 0.f;
	}
	const int32 CurrentIndex = AttackMontage->GetSectionIndex(AnimInstance->Montage_GetCurrentSection(AttackMontage));
	float SectionStart = 0.f;
	float SectionEnd = 0.f;
	AttackMontage->GetSectionStartAndEndTime(CurrentIndex, SectionStart, SectionEnd);

	// 몽타주 시간 → 실제 초(재생 속도 반영). 0으로 나누지 않게 최소값을 둔다.
	const float PlayRate = FMath::Max(AnimInstance->Montage_GetPlayRate(AttackMontage), UE_KINDA_SMALL_NUMBER);
	const float SecondsToSectionEnd = (SectionEnd - AnimInstance->Montage_GetPosition(AttackMontage)) / PlayRate;
	return SecondsToSectionEnd - ComboBlendTime;
}

void UBIAttackAbility::GoToPendingSection()
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	if (!AnimInstance || PendingSection.IsNone())
	{
		return;
	}
	// 점프 직전 자세를 기억했다가 ComboBlendTime 동안 새 자세로 서서히 수렴시킨다.
	// AnimBP의 Inertialization 노드가 이 요청을 처리한다(노드가 없으면 그냥 툭 바뀐다).
	AnimInstance->RequestSlotGroupInertialization(AttackMontage->GetGroupName(), ComboBlendTime);
	AnimInstance->Montage_JumpToSection(PendingSection, AttackMontage);
	PendingSection = NAME_None;
}
#pragma endregion
