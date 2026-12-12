#include "Boss/BIBossAnimInstance.h"

#include "Animation/AnimClassInterface.h"
#include "Animation/BlendSpace.h"
#include "AnimNodes/AnimNode_BlendSpacePlayer.h"
#include "Boss/BIBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Rhythm/BIRhythmSubsystem.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIBossGait, Log, All);

void UBIBossAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	LocomotionPlayer = nullptr;
	ResetGait();
	if (const IAnimClassInterface* AnimClass = IAnimClassInterface::GetFromClass(GetClass()))
	{
		for (const FStructProperty* Property : AnimClass->GetAnimNodeProperties())
		{
			if (Property->Struct == FAnimNode_BlendSpacePlayer::StaticStruct())
			{
				LocomotionPlayer = Property->ContainerPtrToValuePtr<FAnimNode_BlendSpacePlayer>(this);
				break;
			}
		}
	}
}

void UBIBossAnimInstance::NativeUninitializeAnimation()
{
	ResetGait();
	LocomotionPlayer = nullptr;
	Super::NativeUninitializeAnimation();
}

void UBIBossAnimInstance::ResetGait()
{
	if (OriginalAnimationRate.IsSet())
	{
		if (USkeletalMeshComponent* Mesh = GetSkelMeshComponent())
		{
			Mesh->GlobalAnimRateScale = OriginalAnimationRate.GetValue();
		}
		OriginalAnimationRate.Reset();
	}
	GaitBeat = -1.0;
	PreviousAnimationDelta = 0.f;
	MeasuredCycleRate = 0.f;
}

void UBIBossAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const ABIBossCharacter* Boss = Cast<ABIBossCharacter>(TryGetPawnOwner());
	const UWorld* World = GetWorld();
	const UBIRhythmSubsystem* Rhythm = World ? World->GetSubsystem<UBIRhythmSubsystem>() : nullptr;
	const UBlendSpace* BlendSpace = LocomotionPlayer ? LocomotionPlayer->GetBlendSpace() : nullptr;
	static const FName LocomotionName(TEXT("Locomotion_Biped"));
	if (!Boss || !BlendSpace || BlendSpace->GetFName() != LocomotionName || !Rhythm || IsAnyMontagePlaying()
		|| !Boss->GetCharacterMovement()->IsMovingOnGround() || Boss->GetVelocity().SizeSquared2D() < FMath::Square(15.0))
	{
		ResetGait();
		return;
	}

	const double ClockBeat = Rhythm->GetCurrentBeat();
	if (ClockBeat < 0.0)
	{
		ResetGait();
		return;
	}

	const double PreviousBeat = GaitBeat;
	const double ElapsedBeats = World->GetDeltaSeconds() / Rhythm->GetSecondsPerBeat();
	const double PredictedBeat = GaitBeat + ElapsedBeats;
	const double BeatError = ClockBeat - PredictedBeat;
	// Keep the gait moving between Quartz audio buffers, without resetting its phase on each sample.
	GaitBeat = PreviousBeat < 0.0 || FMath::Abs(BeatError) > 0.5 ? ClockBeat
		: PredictedBeat + FMath::Clamp(BeatError, -ElapsedBeats * 0.25, ElapsedBeats * 0.25);

	// The forward jog plants slightly earlier in the cycle than the strafe and backward clips.
	const double Direction = FMath::Abs(LocomotionPlayer->GetFilteredPosition().X);
	const double FirstContactPhase = FMath::Lerp(0.92, 0.98, FMath::Clamp(Direction / 90.0, 0.0, 1.0));
	constexpr double CyclesPerBeat = 0.25; // Two beats per footfall, four beats per left/right cycle.
	const double TargetPhase = FirstContactPhase + GaitBeat * CyclesPerBeat;
	const float AssetLength = LocomotionPlayer->GetCurrentAssetLength();
	const float CurrentPhase = LocomotionPlayer->GetAccumulatedTime();
	const float PhaseAdvance = CurrentPhase - PreviousPhase;
	const float WrappedAdvance = PhaseAdvance - FMath::FloorToFloat(PhaseAdvance);
	if (PreviousAnimationDelta > SMALL_NUMBER && WrappedAdvance > 0.f && WrappedAdvance < 0.5f)
	{
		const float ObservedRate = WrappedAdvance / PreviousAnimationDelta;
		MeasuredCycleRate = MeasuredCycleRate > 0.f
			? FMath::FInterpTo(MeasuredCycleRate, ObservedRate, World->GetDeltaSeconds(), 6.f) : ObservedRate;
	}
	PreviousPhase = CurrentPhase;
	PreviousAnimationDelta = DeltaSeconds;
	const double PhaseError = TargetPhase - ElapsedBeats * CyclesPerBeat - CurrentPhase;
	const double WrappedError = PhaseError - FMath::FloorToDouble(PhaseError + 0.5);
	const double PhaseCorrection = FMath::Clamp(WrappedError * 1.5, -0.3, 0.3);
	USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	if (!OriginalAnimationRate.IsSet())
	{
		OriginalAnimationRate = Mesh->GlobalAnimRateScale;
	}
	// Let the blend-space player advance its own clock so sample times and the evaluated pose stay in sync.
	const double CycleRate = CyclesPerBeat / Rhythm->GetSecondsPerBeat() + PhaseCorrection;
	const float NativeCycleRate = MeasuredCycleRate > 0.f ? MeasuredCycleRate
		: (AssetLength > 0.f ? LocomotionPlayer->GetPlayRate() / AssetLength : 0.f);
	if (NativeCycleRate > SMALL_NUMBER)
	{
		Mesh->GlobalAnimRateScale = FMath::Clamp(static_cast<float>(CycleRate / NativeCycleRate), 0.75f, 4.f);
	}

	if (FMath::FloorToDouble(GaitBeat) > FMath::FloorToDouble(PreviousBeat))
	{
		const float LeftFootHeight = Mesh->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetLocation().Z;
		const float RightFootHeight = Mesh->GetSocketTransform(TEXT("foot_r"), RTS_Component).GetLocation().Z;
		UE_LOG(LogBIBossGait, Verbose, TEXT("Boss gait beat %.3f (Quartz %.3f, cycle %.3f, rate %.2f, foot heights %.1f/%.1f cm, speed %.0f cm/s)"),
			GaitBeat, ClockBeat, CurrentPhase, Mesh->GlobalAnimRateScale, LeftFootHeight, RightFootHeight, Boss->GetVelocity().Size2D());
	}
}
