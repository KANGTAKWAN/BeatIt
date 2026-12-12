#pragma once

#include "Tasks/AITask.h"
#include "Boss/BIBossPreparationFinsTiming.h"
#include "BIAITask_BossPreparation.generated.h"

class UAnimMontage;
class UAnimInstance;
class UAnimSequenceBase;

UCLASS()
class UBIAITask_BossPreparation : public UAITask
{
	GENERATED_BODY()

public:
	explicit UBIAITask_BossPreparation(const FObjectInitializer& ObjectInitializer);

	void Configure(UAnimSequenceBase* InIntroAnimation, UAnimSequenceBase* InIdleAnimation,
		UAnimSequenceBase* InFinsOpenAnimation, UAnimSequenceBase* InFinsSpreadPose, UAnimSequenceBase* InFinsCloseAnimation,
		UAnimSequenceBase* InChaseTransitionAnimation, float InKeepAwayDistance, float InFinsBlendTime, float InFinsSpreadBlendTime,
		const FBIBossPreparationFinsTiming& InFinsTiming);
	FSimpleDelegate OnPrepared;

protected:
	virtual void Activate() override;
	virtual void TickTask(float DeltaTime) override;
	virtual void OnDestroy(bool bInOwnerFinished) override;

private:
	enum class EPhase : uint8 { WaitingForAnimation, Intro, KeepingDistance, ChaseTransition };

	void TryStartIntro();
	void RetreatFrom(const APawn& Boss, const APawn& Target);
	void UpdateIdleAnimations(const APawn& Boss, UAnimInstance& AnimInstance, double Beat, double SecondsPerBeat);
	void StopIdleAnimations(UAnimInstance& AnimInstance);
	void FinishPreparation(UAnimInstance* AnimInstance, double Beat);

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> IntroAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> FinsOpenAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> FinsSpreadPose;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> FinsCloseAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> ChaseTransitionAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> PreparationMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> IdleMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> FinsMontage;

	float KeepAwayDistance = 0.f;
	float FinsBlendTime = 0.f;
	float FinsSpreadBlendTime = 0.f;
	FBIBossPreparationFinsTiming FinsTiming;
	int64 LastRetreatBeat = -1;
	double LastFinsUpdateBeat = -1.0;
	EPhase Phase = EPhase::WaitingForAnimation;
	bool bFinsOpen = false;
	bool bBlendFromIntroToIdle = false;
	bool bBlendFromIntroToFins = false;
};
