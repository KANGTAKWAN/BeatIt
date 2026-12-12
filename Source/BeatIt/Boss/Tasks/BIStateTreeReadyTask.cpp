#include "Boss/Tasks/BIStateTreeReadyTask.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "AIController.h"
#include "Boss/BIBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Rhythm/BIRhythmSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBossPreparation, Log, All);

namespace
{
	constexpr double IdleBreakStartBeat = 25.0;
	const FName PreparationSlot(TEXT("DefaultSlot"));
	const FName PreparationFinsSlot(TEXT("PreparationFins"));
	constexpr float IdleBlendTime = 0.15f;
	constexpr float IntroHandoffBlendTime = 0.3f;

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
}

UBIStateTreeReadyTask::UBIStateTreeReadyTask(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bTickingTask = true;
}

void UBIStateTreeReadyTask::Configure(UAnimSequenceBase* InIntroAnimation, UAnimSequenceBase* InIdleAnimation,
	UAnimSequenceBase* InFinsOpenAnimation, UAnimSequenceBase* InFinsSpreadPose, UAnimSequenceBase* InFinsCloseAnimation,
	UAnimSequenceBase* InChaseTransitionAnimation, float InFinsBlendTime, float InFinsSpreadBlendTime,
	const FBIBossPreparationFinsTiming& InFinsTiming)
{
	IntroAnimation = InIntroAnimation;
	IdleAnimation = InIdleAnimation;
	FinsOpenAnimation = InFinsOpenAnimation;
	FinsSpreadPose = InFinsSpreadPose;
	FinsCloseAnimation = InFinsCloseAnimation;
	ChaseTransitionAnimation = InChaseTransitionAnimation;
	FinsBlendTime = FMath::Max(0.f, InFinsBlendTime);
	FinsSpreadBlendTime = FMath::Max(0.f, InFinsSpreadBlendTime);
	FinsTiming = InFinsTiming;
}

void UBIStateTreeReadyTask::Activate()
{
	Super::Activate();
	if (AAIController* Controller = GetAIController())
	{
		Controller->StopMovement();
		if (ABIBossCharacter* Boss = Cast<ABIBossCharacter>(Controller->GetPawn()))
		{
			Boss->GetCharacterMovement()->StopMovementImmediately();
		}
	}
	TryStartIntro();
}

void UBIStateTreeReadyTask::TryStartIntro()
{
	const AAIController* Controller = GetAIController();
	const ABIBossCharacter* Boss = Controller ? Cast<ABIBossCharacter>(Controller->GetPawn()) : nullptr;
	UAnimInstance* AnimInstance = Boss ? Boss->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return;
	}

	Phase = EPhase::Intro;
	if (IntroAnimation)
	{
		PreparationMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(
			IntroAnimation, PreparationSlot, 0.f, IntroHandoffBlendTime);
	}
	if (PreparationMontage)
	{
		bBlendFromIntroToIdle = true;
		bBlendFromIntroToFins = true;
		const UBIRhythmSubsystem* Rhythm = Boss->GetWorld()->GetSubsystem<UBIRhythmSubsystem>();
		UE_LOG(LogBIBossPreparation, Log, TEXT("Boss starts LevelStart on spawn (clock beat %.3f)"),
			Rhythm ? Rhythm->GetCurrentBeat() : -1.0);
	}
	else
	{
		UE_LOG(LogBIBossPreparation, Warning, TEXT("Boss preparation LevelStart could not play"));
	}
}

void UBIStateTreeReadyTask::TickTask(float DeltaTime)
{
	const AAIController* Controller = GetAIController();
	const ABIBossCharacter* Boss = Controller ? Cast<ABIBossCharacter>(Controller->GetPawn()) : nullptr;
	const UWorld* World = Boss ? Boss->GetWorld() : nullptr;
	const UBIRhythmSubsystem* Rhythm = World ? World->GetSubsystem<UBIRhythmSubsystem>() : nullptr;
	if (!Rhythm)
	{
		EndTask();
		return;
	}

	if (Phase == EPhase::WaitingForAnimation)
	{
		TryStartIntro();
		if (Phase == EPhase::WaitingForAnimation)
		{
			return;
		}
	}
	UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance();
	if (Phase == EPhase::Intro)
	{
		if (PreparationMontage && AnimInstance && AnimInstance->Montage_IsPlaying(PreparationMontage))
		{
			return;
		}
		PreparationMontage = nullptr;
		Phase = EPhase::Idle;
	}

	const double Beat = Rhythm->GetCurrentBeat();
	if (Beat < 0.0)
	{
		return;
	}
	if (Beat >= IdleBreakStartBeat)
	{
		FinishPreparation(AnimInstance, Beat);
		return;
	}

	if (Phase == EPhase::Idle && AnimInstance)
	{
		UpdateIdleAnimations(*AnimInstance, Beat, Rhythm->GetSecondsPerBeat());
	}
}

void UBIStateTreeReadyTask::UpdateIdleAnimations(UAnimInstance& AnimInstance, double Beat, double SecondsPerBeat)
{
	if (IdleAnimation && !IdleMontage)
	{
		const float BlendTime = bBlendFromIntroToIdle ? IntroHandoffBlendTime : IdleBlendTime;
		IdleMontage = PlayIdleLayer(AnimInstance, *IdleAnimation, PreparationSlot, 1.f, true, BlendTime);
		if (IdleMontage)
		{
			bBlendFromIntroToIdle = false;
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
	const FCue Cues[] = {
		{FinsTiming.FirstOpenBeat, EFinsCue::Open, FinsOpenAnimation, TEXT("opens")},
		{FinsTiming.SecondOpenBeat, EFinsCue::Open, FinsOpenAnimation, TEXT("opens")},
		{FinsTiming.SpreadBeat, EFinsCue::Spread, FinsSpreadPose, TEXT("spreads")},
		{FinsTiming.CloseBeat, EFinsCue::Close, FinsCloseAnimation, TEXT("closes")},
	};

	constexpr double BeatsPerBar = 4.0;
	const double BarStartBeat = FMath::FloorToDouble(Beat / BeatsPerBar) * BeatsPerBar;
	double LatestCueBeat = LastFinsUpdateBeat >= 0.0 ? LastFinsUpdateBeat : FMath::FloorToDouble(Beat) - UE_DOUBLE_KINDA_SMALL_NUMBER;
	LastFinsUpdateBeat = Beat;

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

	if (!LatestCue || !LatestCue->Animation || (!bFinsOpen && LatestCue->Type != EFinsCue::Open))
	{
		return;
	}

	const bool bClose = LatestCue->Type == EFinsCue::Close;
	const bool bFirstOpenAfterIntro = bBlendFromIntroToFins && LatestCue->Type == EFinsCue::Open;
	const float BlendTime = LatestCue->Type == EFinsCue::Spread ? FinsSpreadBlendTime : FinsBlendTime;
	const float BlendInTime = bFirstOpenAfterIntro ? IntroHandoffBlendTime : BlendTime;
	const double CloseDuration = FMath::Max(0.05f, FinsTiming.CloseDurationBeats) * SecondsPerBeat;
	const float PlayRate = bClose ? static_cast<float>(LatestCue->Animation->GetPlayLength() / CloseDuration) : 1.f;
	if (UAnimMontage* Montage = PlayIdleLayer(
		AnimInstance, *LatestCue->Animation, PreparationFinsSlot, PlayRate, !bClose, BlendInTime, FinsBlendTime))
	{
		if (FinsMontage)
		{
			AnimInstance.Montage_Stop(BlendTime, FinsMontage);
		}
		FinsMontage = Montage;
		bFinsOpen = !bClose;
		if (bFirstOpenAfterIntro)
		{
			bBlendFromIntroToFins = false;
		}
		UE_LOG(LogBIBossPreparation, Log, TEXT("Boss %s idle fins at beat %.3f (bar beat %.2f)"),
			LatestCue->LogName, Beat, LatestCue->BarBeat);
	}
}

void UBIStateTreeReadyTask::StopIdleAnimations(UAnimInstance& AnimInstance)
{
	if (FinsMontage)
	{
		AnimInstance.Montage_Stop(FinsBlendTime, FinsMontage);
		FinsMontage = nullptr;
	}
	if (IdleMontage)
	{
		AnimInstance.Montage_Stop(IdleBlendTime, IdleMontage);
		IdleMontage = nullptr;
	}
	bFinsOpen = false;
	LastFinsUpdateBeat = -1.0;
}

void UBIStateTreeReadyTask::FinishPreparation(UAnimInstance* AnimInstance, double Beat)
{
	if (Phase != EPhase::ChaseTransition)
	{
		Phase = EPhase::ChaseTransition;
		GetAIController()->StopMovement();
		if (AnimInstance && ChaseTransitionAnimation)
		{
			FMontageBlendSettings BlendIn;
			BlendIn.Blend.BlendTime = 0.35f;
			BlendIn.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
			FMontageBlendSettings BlendOut;
			BlendOut.Blend.BlendTime = 0.2f;
			BlendOut.Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
			// Starting the new montage also blends out the still-active idle in this slot.
			PreparationMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage_WithBlendSettings(
				ChaseTransitionAnimation, PreparationSlot, BlendIn, BlendOut);
			if (PreparationMontage)
			{
				IdleMontage = nullptr;
				if (FinsMontage)
				{
					AnimInstance->Montage_StopWithBlendSettings(BlendIn, FinsMontage);
					FinsMontage = nullptr;
				}
				UE_LOG(LogBIBossPreparation, Log, TEXT("Boss plays chase transition at beat %.3f"), Beat);
			}
		}
	}
	if (AnimInstance && PreparationMontage && AnimInstance->Montage_IsPlaying(PreparationMontage))
	{
		return;
	}

	UE_LOG(LogBIBossPreparation, Log, TEXT("Boss preparation completed at beat %.3f"), Beat);
	FSimpleDelegate Completion = MoveTemp(OnPrepared);
	EndTask();
	Completion.ExecuteIfBound();
}

void UBIStateTreeReadyTask::OnDestroy(bool bInOwnerFinished)
{
	OnPrepared.Unbind();
	if (AAIController* Controller = GetAIController())
	{
		Controller->StopMovement();
		if (const ABIBossCharacter* Boss = Cast<ABIBossCharacter>(Controller->GetPawn()))
		{
			if (UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance())
			{
				StopIdleAnimations(*AnimInstance);
				if (PreparationMontage)
				{
					AnimInstance->Montage_Stop(0.2f, PreparationMontage);
				}
			}
		}
	}
	Super::OnDestroy(bInOwnerFinished);
}
