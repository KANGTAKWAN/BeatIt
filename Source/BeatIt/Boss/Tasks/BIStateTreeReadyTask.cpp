#include "Boss/Tasks/BIStateTreeReadyTask.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Boss/BIBossAIController.h"
#include "Boss/BIBossCharacter.h"
#include "GAS/BIGameplayTags.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "StateTreeExecutionContext.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBossPreparation, Log, All);

namespace
{
	using FData = FBIStateTreeReadyTaskInstanceData;
	using EPhase = EBIBossReadyPhase;

	constexpr double IdleBreakStartBeat = 25.0;
	const FName PreparationSlot(TEXT("DefaultSlot"));
	const FName PreparationFinsSlot(TEXT("PreparationFins"));
	constexpr float IdleBlendTime = 0.15f;
	constexpr float IntroHandoffBlendTime = 0.3f;
	/** 등장 애니메이션의 첫 프레임이 맞춰지는 박(BGM 시작). */
	constexpr double IntroStartBeat = 0.0;
	/** 이보다 크게 벌어지면 몽타주 위치를 박자에 맞춘다(초). 평소의 프레임 오차로는 건드리지 않는다. */
	constexpr float BeatSyncTolerance = 0.05f;

	ABIBossCharacter* GetBoss(const FData& Data)
	{
		return Data.AIController ? Cast<ABIBossCharacter>(Data.AIController->GetPawn()) : nullptr;
	}

	UAnimInstance* GetAnimInstance(const FData& Data)
	{
		const ABIBossCharacter* Boss = GetBoss(Data);
		return Boss ? Boss->GetMesh()->GetAnimInstance() : nullptr;
	}

	UAnimMontage* PlayIdleLayer(UAnimInstance& AnimInstance, UAnimSequenceBase& Animation,
		FName Slot, float PlayRate, bool bLoop, float BlendInTime = IdleBlendTime, float BlendOutTime = IdleBlendTime)
	{
		UAnimMontage* Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(
			&Animation, Slot, BlendInTime, BlendOutTime);
		// Keep the idle base and the fins slot active at the same time.
		if (!Montage || AnimInstance.Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, 0.f, false) <= 0.f)
		{
			return nullptr;
		}
		if (bLoop)
		{
			const FName Section = Montage->GetSectionName(0);
			AnimInstance.Montage_SetNextSection(Section, Section, Montage);
		}
		return Montage;
	}

	/**
	 * StartBeat에 시작한 몽타주를 박자 위치로 되돌린다.
	 * 박자 클록은 오디오 스레드에서 흐르지만 몽타주는 게임 프레임만큼만 진행되고, 긴 멈칫은 프레임 시간이 잘려
	 * (WorldSettings MaxUndilatedFrameTime) 애니메이션이 영구히 뒤처진다.
	 */
	void SyncMontageToBeat(UAnimInstance& AnimInstance, UAnimMontage& Montage, double StartBeat, double Beat,
		double SecondsPerBeat)
	{
		const float Expected = static_cast<float>((Beat - StartBeat) * SecondsPerBeat);
		if (Expected >= 0.f && Expected < Montage.GetPlayLength()
			&& FMath::Abs(AnimInstance.Montage_GetPosition(&Montage) - Expected) > BeatSyncTolerance)
		{
			AnimInstance.Montage_SetPosition(&Montage, Expected);
		}
	}

	void TryStartIntro(FData& Data)
	{
		const ABIBossCharacter* Boss = GetBoss(Data);
		UAnimInstance* AnimInstance = GetAnimInstance(Data);
		if (!AnimInstance)
		{
			return;
		}

		Data.Phase = EPhase::Intro;
		if (Data.IntroAnimation)
		{
			Data.PreparationMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(
				Data.IntroAnimation, PreparationSlot, 0.f, IntroHandoffBlendTime);
		}
		if (Data.PreparationMontage)
		{
			Data.bBlendFromIntroToIdle = true;
			Data.bBlendFromIntroToFins = true;
			const UBIRhythmSubsystem* Rhythm = Boss->GetWorld()->GetSubsystem<UBIRhythmSubsystem>();
			if (!Rhythm || Rhythm->GetCurrentBeat() < IntroStartBeat)
			{
				// BGM이 시작될 때까지 첫 프레임 자세로 기다린다.
				AnimInstance->Montage_Pause(Data.PreparationMontage);
				Data.bIntroWaitingForClock = true;
			}
			UE_LOG(LogBIBossPreparation, Log, TEXT("Boss starts LevelStart on spawn (clock beat %.3f)"),
				Rhythm ? Rhythm->GetCurrentBeat() : -1.0);
		}
		else
		{
			UE_LOG(LogBIBossPreparation, Warning, TEXT("Boss preparation LevelStart could not play"));
		}
	}

	void UpdateIdleAnimations(FData& Data, UAnimInstance& AnimInstance, double Beat, double SecondsPerBeat)
	{
		if (Data.IdleAnimation && !Data.IdleMontage)
		{
			const float BlendTime = Data.bBlendFromIntroToIdle ? IntroHandoffBlendTime : IdleBlendTime;
			Data.IdleMontage = PlayIdleLayer(AnimInstance, *Data.IdleAnimation, PreparationSlot, 1.f, true, BlendTime);
			if (Data.IdleMontage)
			{
				Data.bBlendFromIntroToIdle = false;
				UE_LOG(LogBIBossPreparation, Log, TEXT("Boss starts preparation Idle at beat %.3f"), Beat);
			}
		}

		enum class EFinsCue : uint8 { Open, Spread, Close };
		struct FCue
		{
			float BarBeat;
			EFinsCue Type;
			UAnimSequenceBase* Animation;
			const TCHAR* LogName;
		};
		const FBIBossPreparationFinsTiming& Timing = Data.FinsTiming;
		const FCue Cues[] = {
			{Timing.FirstOpenBeat, EFinsCue::Open, Data.FinsOpenAnimation, TEXT("opens")},
			{Timing.SecondOpenBeat, EFinsCue::Open, Data.FinsOpenAnimation, TEXT("opens")},
			{Timing.SpreadBeat, EFinsCue::Spread, Data.FinsSpreadPose, TEXT("spreads")},
			{Timing.CloseBeat, EFinsCue::Close, Data.FinsCloseAnimation, TEXT("closes")},
		};

		constexpr double BeatsPerBar = 4.0;
		const double BarStartBeat = FMath::FloorToDouble(Beat / BeatsPerBar) * BeatsPerBar;
		double LatestCueBeat = Data.LastFinsUpdateBeat >= 0.0 ? Data.LastFinsUpdateBeat : FMath::FloorToDouble(Beat) - UE_DOUBLE_KINDA_SMALL_NUMBER;
		Data.LastFinsUpdateBeat = Beat;

		// After a hitch, only play the most recent cue and keep the animation on the current beat.
		const FCue* LatestCue = nullptr;
		for (const FCue& Cue : Cues)
		{
			double CueBeat = BarStartBeat + FMath::Clamp(Cue.BarBeat, 1.f, 4.99f) - 1.0;
			if (CueBeat > Beat)
			{
				CueBeat -= BeatsPerBar;
			}
			if (CueBeat > LatestCueBeat || (LatestCue && CueBeat == LatestCueBeat))
			{
				LatestCueBeat = CueBeat;
				LatestCue = &Cue;
			}
		}

		if (!LatestCue || !LatestCue->Animation || (!Data.bFinsOpen && LatestCue->Type != EFinsCue::Open))
		{
			return;
		}

		const bool bClose = LatestCue->Type == EFinsCue::Close;
		const bool bFirstOpenAfterIntro = Data.bBlendFromIntroToFins && LatestCue->Type == EFinsCue::Open;
		const float BlendTime = LatestCue->Type == EFinsCue::Spread ? Data.FinsSpreadBlendTime : Data.FinsBlendTime;
		const float BlendInTime = bFirstOpenAfterIntro ? IntroHandoffBlendTime : BlendTime;
		const double CloseDuration = FMath::Max(0.05f, Timing.CloseDurationBeats) * SecondsPerBeat;
		const float PlayRate = bClose ? static_cast<float>(LatestCue->Animation->GetPlayLength() / CloseDuration) : 1.f;
		if (UAnimMontage* Montage = PlayIdleLayer(
			AnimInstance, *LatestCue->Animation, PreparationFinsSlot, PlayRate, !bClose, BlendInTime, Data.FinsBlendTime))
		{
			if (Data.FinsMontage)
			{
				AnimInstance.Montage_Stop(BlendTime, Data.FinsMontage);
			}
			Data.FinsMontage = Montage;
			Data.bFinsOpen = !bClose;
			if (bFirstOpenAfterIntro)
			{
				Data.bBlendFromIntroToFins = false;
			}
			UE_LOG(LogBIBossPreparation, Log, TEXT("Boss %s idle fins at beat %.3f (bar beat %.2f)"),
				LatestCue->LogName, Beat, LatestCue->BarBeat);
		}
	}

	void StopIdleAnimations(FData& Data, UAnimInstance& AnimInstance)
	{
		if (Data.FinsMontage)
		{
			AnimInstance.Montage_Stop(Data.FinsBlendTime, Data.FinsMontage);
			Data.FinsMontage = nullptr;
		}
		if (Data.IdleMontage)
		{
			AnimInstance.Montage_Stop(IdleBlendTime, Data.IdleMontage);
			Data.IdleMontage = nullptr;
		}
		Data.bFinsOpen = false;
		Data.LastFinsUpdateBeat = -1.0;
	}

	/** 아이들 브레이크를 재생하고, 끝나면 Succeeded. */
	EStateTreeRunStatus UpdateChaseTransition(FData& Data, UAnimInstance* AnimInstance, double Beat, double SecondsPerBeat)
	{
		if (Data.Phase != EPhase::ChaseTransition)
		{
			Data.Phase = EPhase::ChaseTransition;
			Data.AIController->StopMovement();
			if (AnimInstance && Data.ChaseTransitionAnimation)
			{
				FMontageBlendSettings BlendIn;
				BlendIn.Blend.BlendTime = 0.35f;
				BlendIn.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
				FMontageBlendSettings BlendOut;
				BlendOut.Blend.BlendTime = 0.2f;
				BlendOut.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
				// Starting the new montage also blends out the still-active idle in this slot.
				Data.PreparationMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage_WithBlendSettings(
					Data.ChaseTransitionAnimation, PreparationSlot, BlendIn, BlendOut);
				if (Data.PreparationMontage)
				{
					Data.IdleMontage = nullptr;
					if (Data.FinsMontage)
					{
						AnimInstance->Montage_StopWithBlendSettings(BlendIn, Data.FinsMontage);
						Data.FinsMontage = nullptr;
					}
					UE_LOG(LogBIBossPreparation, Log, TEXT("Boss plays chase transition at beat %.3f"), Beat);
				}
			}
		}
		if (AnimInstance && Data.PreparationMontage && AnimInstance->Montage_IsPlaying(Data.PreparationMontage))
		{
			SyncMontageToBeat(*AnimInstance, *Data.PreparationMontage, IdleBreakStartBeat, Beat, SecondsPerBeat);
			return EStateTreeRunStatus::Running;
		}

		UE_LOG(LogBIBossPreparation, Log, TEXT("Boss preparation completed at beat %.3f"), Beat);
		if (ABIBossAIController* BossController = Cast<ABIBossAIController>(Data.AIController))
		{
			BossController->AcquireTarget();
		}
		return EStateTreeRunStatus::Succeeded;
	}
}

EStateTreeRunStatus FBIStateTreeReadyTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ABIBossAIController* BossController = Cast<ABIBossAIController>(Data.AIController);
	ABIBossCharacter* Boss = GetBoss(Data);
	if (!BossController || !Boss)
	{
		return EStateTreeRunStatus::Failed;
	}

	// 상태에 다시 들어와도 처음부터 시작하도록 실행 중 상태를 모두 초기화한다.
	Data = FInstanceDataType();
	Data.AIController = BossController;
	Data.IntroAnimation = BossController->PreparationIntro.LoadSynchronous();
	Data.IdleAnimation = BossController->PreparationIdle.LoadSynchronous();
	Data.FinsOpenAnimation = BossController->PreparationFinsOpen.LoadSynchronous();
	Data.FinsSpreadPose = BossController->PreparationFinsSpread.LoadSynchronous();
	Data.FinsCloseAnimation = BossController->PreparationFinsClose.LoadSynchronous();
	Data.ChaseTransitionAnimation = BossController->PreparationChaseTransition.LoadSynchronous();
	Data.FinsBlendTime = FMath::Max(0.f, BossController->PreparationFinsBlendTime);
	Data.FinsSpreadBlendTime = FMath::Max(0.f, BossController->PreparationFinsSpreadBlendTime);
	Data.FinsTiming = BossController->PreparationFinsTiming;

	Data.AIController->StopMovement();
	Boss->GetCharacterMovement()->StopMovementImmediately();
	// 등장 연출 중에는 맞지 않는다. 추격으로 넘어가면서 상태를 나갈 때 뗀다(ExitState).
	Boss->GetAbilitySystemComponent()->AddLooseGameplayTag(BITags::State_Invulnerable);
	TryStartIntro(Data);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBIStateTreeReadyTask::Tick(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const ABIBossCharacter* Boss = GetBoss(Data);
	const UBIRhythmSubsystem* Rhythm = Boss ? Boss->GetWorld()->GetSubsystem<UBIRhythmSubsystem>() : nullptr;
	if (!Rhythm)
	{
		return EStateTreeRunStatus::Failed;
	}

	if (Data.Phase == EPhase::WaitingForAnimation)
	{
		TryStartIntro(Data);
		if (Data.Phase == EPhase::WaitingForAnimation)
		{
			return EStateTreeRunStatus::Running;
		}
	}
	UAnimInstance* AnimInstance = GetAnimInstance(Data);
	const double Beat = Rhythm->GetCurrentBeat();
	const double SecondsPerBeat = Rhythm->GetSecondsPerBeat();
	if (Data.Phase == EPhase::Intro)
	{
		if (Data.PreparationMontage && AnimInstance)
		{
			if (Beat < IntroStartBeat)
			{
				return EStateTreeRunStatus::Running;
			}
			if (Data.bIntroWaitingForClock)
			{
				Data.bIntroWaitingForClock = false;
				AnimInstance->Montage_Resume(Data.PreparationMontage);
			}
			if (AnimInstance->Montage_IsPlaying(Data.PreparationMontage))
			{
				SyncMontageToBeat(*AnimInstance, *Data.PreparationMontage, IntroStartBeat, Beat, SecondsPerBeat);
				return EStateTreeRunStatus::Running;
			}
		}
		Data.PreparationMontage = nullptr;
		Data.Phase = EPhase::Idle;
	}

	if (Beat < 0.0)
	{
		return EStateTreeRunStatus::Running;
	}
	if (Beat >= IdleBreakStartBeat)
	{
		return UpdateChaseTransition(Data, AnimInstance, Beat, SecondsPerBeat);
	}
	if (Data.Phase == EPhase::Idle && AnimInstance)
	{
		UpdateIdleAnimations(Data, *AnimInstance, Beat, SecondsPerBeat);
	}
	return EStateTreeRunStatus::Running;
}

void FBIStateTreeReadyTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.AIController)
	{
		return;
	}
	Data.AIController->StopMovement();
	if (const ABIBossCharacter* Boss = GetBoss(Data))
	{
		Boss->GetAbilitySystemComponent()->RemoveLooseGameplayTag(BITags::State_Invulnerable);
		if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
		{
			StopIdleAnimations(Data, *AnimInstance);
			if (Data.PreparationMontage)
			{
				AnimInstance->Montage_Stop(0.2f, Data.PreparationMontage);
				Data.PreparationMontage = nullptr;
			}
		}
	}
}
