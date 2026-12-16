#include "GAS/Abilities/BIBlockAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Character/BICharacterBase.h"
#include "Components/AudioComponent.h"
#include "GAS/BIGameplayTags.h"
#include "Kismet/GameplayStatics.h"

#pragma region GAS
UBIBlockAbility::UBIBlockAbility()
{
	// 캐릭터당 인스턴스 하나. TryBlock은 AttributeSet이 이 인스턴스를 찾아 부른다.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	SetAssetTags(FGameplayTagContainer(BITags::Ability_Block));

	// 막기 중에는 공격이 나가지 않는다. 반대로 공격·회피 중 막기 금지는 각 Ability가 막는다.
	BlockAbilitiesWithTag.AddTag(BITags::Ability_Attack);

	// 실행 중에만 "막기 자세" 상태. 끝나거나 취소되면 GAS가 뗀다.
	ActivationOwnedTags.AddTag(BITags::State_Blocking);
}

void UBIBlockAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	// 몽타주는 보이기만 할 뿐, Ability는 키를 떼야 끝난다.
	// 반복은 몽타주 에셋의 섹션 루프(Default → Default)가 한다. 루프가 없으면 한 번 재생 후 자세가 풀린다.
	// bStopWhenAbilityEnds: 키를 떼서 Ability가 끝나면 몽타주도 (블렌드 아웃하며) 멈춘다.
	if (BlockMontage && ActorInfo->GetAnimInstance())
	{
		UAbilityTask_PlayMontageAndWait* PlayMontage = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			this, NAME_None, BlockMontage, /*Rate=*/1.f, /*StartSection=*/NAME_None, /*bStopWhenAbilityEnds=*/true);
		PlayMontage->ReadyForActivation();
	}

	// 몽타주 반복마다 다시 울리지 않도록 노티파이가 아닌 여기서 한 번만 재생한다.
	const ABICharacterBase* Blocker = Cast<ABICharacterBase>(ActorInfo->AvatarActor.Get());
	if (Blocker && Blocker->SoundSlots)
	{
		StartSound = UGameplayStatics::SpawnSoundAttached(Blocker->SoundSlots->BlockStart, Blocker->GetRootComponent());
	}
}

void UBIBlockAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (StartSound)
	{
		StartSound->FadeOut(0.15f, 0.f);
		StartSound = nullptr;
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UBIBlockAbility::TryBlock(const AActor* Attacker, float& InOutDamage)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC || !IsInFront(Attacker))
	{
		return false; // 뒤·옆에서 맞음: 막지 못한다(막기 자세는 유지).
	}

	if (BlockCostEffect)
	{
		// 낼 수 있는가: Ability의 Cost 확인(UGameplayAbility::CheckCost)과 같은 방식. 0 아래로 내려가면 못 낸다.
		const UGameplayEffect* CostGE = BlockCostEffect->GetDefaultObject<UGameplayEffect>();
		if (!ASC->CanApplyAttributeModifiers(CostGE, GetAbilityLevel(), MakeEffectContext(CurrentSpecHandle, CurrentActorInfo)))
		{
			// 가드 브레이크: 이번 피해는 그대로 받고 막기가 풀린다. 키를 다시 눌러야 다시 막는다.
			CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateCancelAbility=*/true);
			return false;
		}

		// 스태미나 사용(GE). 줄어들면 캐릭터의 스태미나 회복이 잠시 멈춘다(ABIPlayerCharacter::HandleStaminaChanged).
		const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(BlockCostEffect, GetAbilityLevel());
		ApplyGameplayEffectSpecToOwner(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, Spec);
	}

	InOutDamage *= 1.f - DamageReduction;
	if (const ABICharacterBase* Blocker = Cast<ABICharacterBase>(GetAvatarActorFromActorInfo()))
	{
		Blocker->PlaySlotSound(&UBISoundSlots::BlockSuccess, Blocker->GetActorLocation());
	}
	return true;
}

bool UBIBlockAbility::IsInFront(const AActor* Attacker) const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || !Attacker)
	{
		return true; // 방향을 알 수 없으면 막은 것으로 본다.
	}
	const FVector ToAttacker = (Attacker->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D();
	if (ToAttacker.IsNearlyZero())
	{
		return true; // 겹쳐 있음
	}
	const FVector Forward = Avatar->GetActorForwardVector().GetSafeNormal2D();
	// 두 방향 사이 각이 BlockAngle/2 이하인가 = 내적이 cos(BlockAngle/2) 이상인가.
	return FVector::DotProduct(Forward, ToAttacker) >= FMath::Cos(FMath::DegreesToRadians(BlockAngle * 0.5f));
}
#pragma endregion
