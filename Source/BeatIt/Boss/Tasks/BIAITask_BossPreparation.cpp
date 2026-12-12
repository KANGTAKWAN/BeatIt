#include "Boss/Tasks/BIAITask_BossPreparation.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Boss/BIBossAIController.h"
#include "Boss/BIBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Rhythm/BIRhythmSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBossPreparation, Log, All);

namespace
{
	constexpr double CombatStartBeat = 30.0;
	constexpr float RetreatBuffer = 150.f;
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

UBIAITask_BossPreparation::UBIAITask_BossPreparation(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bTickingTask = true;
}

void UBIAITask_BossPreparation::Configure(UAnimSequenceBase* InIntroAnimation, UAnimSequenceBase* InIdleAnimation,
	UAnimSequenceBase* InFinsOpenAnimation, UAnimSequenceBase* InFinsSpreadPose, UAnimSequenceBase* InFinsCloseAnimation,
	UAnimSequenceBase* InChaseTransitionAnimation, float InKeepAwayDistance, float InFinsBlendTime, float InFinsSpreadBlendTime,
	const FBIBossPreparationFinsTiming& InFinsTiming)
{
	IntroAnimation = InIntroAnimation;
	IdleAnimation = InIdleAnimation;
	FinsOpenAnimation = InFinsOpenAnimation;
	FinsSpreadPose = InFinsSpreadPose;
	FinsCloseAnimation = InFinsCloseAnimation;
	ChaseTransitionAnimation = InChaseTransitionAnimation;
	KeepAwayDistance = InKeepAwayDistance;
	FinsBlendTime = FMath::Max(0.f, InFinsBlendTime);
	FinsSpreadBlendTime = FMath::Max(0.f, InFinsSpreadBlendTime);
	FinsTiming = InFinsTiming;
}

void UBIAITask_BossPreparation::Activate()
{
	Super::Activate();
	TryStartIntro();
}

void UBIAITask_BossPreparation::TryStartIntro()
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

void UBIAITask_BossPreparation::TickTask(float DeltaTime)
{
	ABIBossAIController* Controller = Cast<ABIBossAIController>(GetAIController());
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
		Phase = EPhase::KeepingDistance;
	}

	const double Beat = Rhythm->GetCurrentBeat();
	if (Beat < 0.0)
	{
		return;
	}
	if (Beat >= CombatStartBeat)
	{
		FinishPreparation(AnimInstance, Beat);
		return;
	}

	if (!IsValid(Controller->TargetPlayer))
	{
		const APlayerController* PlayerController = World->GetFirstPlayerController();
		Controller->TargetPlayer = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (Controller->TargetPlayer)
		{
			Controller->SetFocus(Controller->TargetPlayer);
		}
	}

	const APawn* Target = Controller->TargetPlayer.Get();
	const int64 BeatIndex = FMath::FloorToInt64(Beat);
	if (Target && BeatIndex != LastRetreatBeat)
	{
		LastRetreatBeat = BeatIndex;
		RetreatFrom(*Boss, *Target);
	}
	if (Phase == EPhase::KeepingDistance && AnimInstance)
	{
		UpdateIdleAnimations(*Boss, *AnimInstance, Beat, Rhythm->GetSecondsPerBeat());
	}
}

void UBIAITask_BossPreparation::UpdateIdleAnimations(const APawn& Boss, UAnimInstance& AnimInstance, double Beat, double SecondsPerBeat)
{
	const bool bStandingStill = GetAIController()->GetMoveStatus() == EPathFollowingStatus::Idle
		&& Boss.GetVelocity().SizeSquared2D() < FMath::Square(10.0);
	if (!bStandingStill)
	{
		StopIdleAnimations(AnimInstance);
		return;
	}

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

void UBIAITask_BossPreparation::StopIdleAnimations(UAnimInstance& AnimInstance)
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

void UBIAITask_BossPreparation::FinishPreparation(UAnimInstance* AnimInstance, double Beat)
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

void UBIAITask_BossPreparation::RetreatFrom(const APawn& Boss, const APawn& Target)
{
	const FVector BossLocation = Boss.GetActorLocation();
	const FVector TargetLocation = Target.GetActorLocation();
	const double Distance = FVector::Dist2D(BossLocation, TargetLocation);
	if (Distance >= KeepAwayDistance)
	{
		return;
	}

	AAIController* Controller = GetAIController();
	if (Controller->GetMoveStatus() == EPathFollowingStatus::Moving
		&& FVector::Dist2D(Controller->GetImmediateMoveDestination(), TargetLocation) >= KeepAwayDistance)
	{
		return;
	}

	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Boss.GetWorld());
	if (!Nav)
	{
		return;
	}

	const FVector Away = (BossLocation - TargetLocation).GetSafeNormal2D();
	const FVector RetreatDirection = Away.IsNearlyZero() ? -Boss.GetActorForwardVector() : Away;
	const double RetreatDistance = KeepAwayDistance - Distance + RetreatBuffer;
	for (const float Angle : {0.f, -45.f, 45.f, -90.f, 90.f})
	{
		const FVector Candidate = BossLocation + RetreatDirection.RotateAngleAxis(Angle, FVector::UpVector) * RetreatDistance;
		FNavLocation Destination;
		if (Nav->ProjectPointToNavigation(Candidate, Destination, FVector(100.f, 100.f, 250.f))
			&& FVector::Dist2D(Destination.Location, TargetLocation) > Distance + 40.0
			&& Controller->MoveToLocation(Destination.Location, 50.f, false, true, false, true, nullptr, false)
				== EPathFollowingRequestResult::RequestSuccessful)
		{
			UE_LOG(LogBIBossPreparation, Log, TEXT("Boss preparation retreats from %.0f cm toward %.0f cm"),
				Distance, FVector::Dist2D(Destination.Location, TargetLocation));
			return;
		}
	}
}

void UBIAITask_BossPreparation::OnDestroy(bool bInOwnerFinished)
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
