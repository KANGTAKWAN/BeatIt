#include "GAS/Abilities/BIPlayerDanceAbility.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/BIAttributeSet.h"
#include "GAS/BIGameplayTags.h"
#include "Player/BIPlayerCharacter.h"

namespace
{
	DEFINE_LOG_CATEGORY_STATIC(LogBIPlayerDanceAbility, Log, All);
	constexpr float HealInterval = 0.1f;
	constexpr float BlendTime = 0.15f;
	const FName DanceSlot(TEXT("DefaultSlot"));
	const FName HealAmountName(TEXT("DanceHealAmount"));
}

UBIPlayerDanceHealingEffect::UBIPlayerDanceHealingEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Period = FScalableFloat(HealInterval);
	bExecutePeriodicEffectOnApplication = false;

	FSetByCallerFloat HealAmount;
	HealAmount.DataName = HealAmountName;
	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UBIAttributeSet::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(HealAmount);
}

UBIPlayerDanceAbility::UBIPlayerDanceAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
	bRetriggerInstancedAbility = true;

	FAbilityTriggerData& Trigger = AbilityTriggers.AddDefaulted_GetRef();
	Trigger.TriggerTag = BITags::Event_Dance_Start;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
}

void UBIPlayerDanceAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* AbilitySystem = ActorInfo->AbilitySystemComponent.Get();
	ABIPlayerCharacter* Player = Cast<ABIPlayerCharacter>(ActorInfo->AvatarActor.Get());
	UAnimSequence* Dance = Player ? Player->GetDanceAnimation() : nullptr;
	if (!AbilitySystem || !Dance || !TriggerEventData
		|| AbilitySystem->GetNumericAttribute(UBIAttributeSet::GetHealthAttribute()) <= 0.f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
		return;
	}

	const float StartTime = FMath::Clamp(TriggerEventData->EventMagnitude, 0.f, Dance->GetPlayLength());
	if (StartTime >= Dance->GetPlayLength())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
		return;
	}

	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Player);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
		UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
		if (!Asset || Asset->GetSkeleton() != Dance->GetSkeleton() || !AnimInstance)
		{
			continue;
		}

		UAnimMontage* Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(
			Dance, DanceSlot, BlendTime, BlendTime, 1.f, 1, -1.f, StartTime);
		if (!Montage)
		{
			break;
		}

		DanceAnimInstance = AnimInstance;
		DanceMontage = Montage;
		// 춤은 제자리에서 춘다. 남은 이동 관성을 없앤다(움직이면 캐릭터가 춤을 취소한다).
		Player->GetCharacterMovement()->StopMovementImmediately();
		FOnMontageEnded EndDelegate = FOnMontageEnded::CreateUObject(this, &UBIPlayerDanceAbility::OnMontageEnded);
		AnimInstance->Montage_SetEndDelegate(EndDelegate, Montage);
		FOnMontageBlendingOutStarted BlendDelegate = FOnMontageBlendingOutStarted::CreateUObject(
			this, &UBIPlayerDanceAbility::OnMontageBlendingOut);
		AnimInstance->Montage_SetBlendingOutDelegate(BlendDelegate, Montage);
		HealthChangedHandle = AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBIAttributeSet::GetHealthAttribute())
			.AddUObject(this, &UBIPlayerDanceAbility::OnHealthChanged);
		if (ActorInfo->IsNetAuthority())
		{
			StartHealing(*AbilitySystem, Player->GetDanceHealFractionPerSecond());
		}
		UE_LOG(LogBIPlayerDanceAbility, Verbose, TEXT("Dance started on %s at %.3f seconds"), *Mesh->GetName(), StartTime);
		return;
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
}

void UBIPlayerDanceAbility::StartHealing(UAbilitySystemComponent& AbilitySystem, float HealFractionPerSecond)
{
	const float HealAmount = AbilitySystem.GetNumericAttribute(UBIAttributeSet::GetMaxHealthAttribute())
		* HealFractionPerSecond * HealInterval;
	if (HealAmount > 0.f)
	{
		FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(UBIPlayerDanceHealingEffect::StaticClass());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(HealAmountName, HealAmount);
			HealingEffect = AbilitySystem.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	}
}

void UBIPlayerDanceAbility::OnMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
	if (bInterrupted && Montage == DanceMontage.Get())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, true);
	}
}

void UBIPlayerDanceAbility::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (Montage == DanceMontage.Get())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, bInterrupted);
	}
}

void UBIPlayerDanceAbility::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue <= 0.f)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, true);
	}
}

void UBIPlayerDanceAbility::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (!IsEndAbilityValid(Handle, ActorInfo))
	{
		return;
	}

	if (UAbilitySystemComponent* AbilitySystem = ActorInfo->AbilitySystemComponent.Get())
	{
		AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBIAttributeSet::GetHealthAttribute()).Remove(HealthChangedHandle);
		if (HealingEffect.IsValid())
		{
			AbilitySystem->RemoveActiveGameplayEffect(HealingEffect);
		}
	}
	HealthChangedHandle.Reset();
	HealingEffect.Invalidate();

	UAnimMontage* Montage = DanceMontage.Get();
	DanceMontage.Reset();
	if (UAnimInstance* AnimInstance = DanceAnimInstance.Get(); Montage && AnimInstance
		&& AnimInstance->Montage_IsPlaying(Montage))
	{
		AnimInstance->Montage_Stop(BlendTime, Montage);
	}
	DanceAnimInstance.Reset();
	UE_LOG(LogBIPlayerDanceAbility, Verbose, TEXT("Dance ability ended (cancelled: %d)"), bWasCancelled);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
