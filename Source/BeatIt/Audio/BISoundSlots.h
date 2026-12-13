#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BISoundSlots.generated.h"

class USoundBase;

/** 동작에 맞춰 한 번 재생할 수 있는 효과음. 명중 판정, 반복음, UI는 제외한다. */
UENUM(BlueprintType)
enum class EBIAnimationSound : uint8
{
	None,
	AttackSwing,
	HeavyAttackSwing,
	LightHits,
	MediumHits,
	HeavyHit,
	Dodge,
	Footsteps,
	Jump,
	Land,
	IntroLand,
	FinsOpen,
	FinsClose,
	IdleBreakRoar,
	Swing1,
	Swing2,
	Swing3,
	SmashJump,
	RollIgnite
};

/** 공용 효과음 설정. 비어 있는 슬롯은 소리를 재생하지 않는다. */
UCLASS(BlueprintType)
class BEATIT_API UBISoundSlots : public UDataAsset
{
	GENERATED_BODY()

public:
	UBISoundSlots();
	USoundBase* ResolveAnimationSound(EBIAnimationSound Slot) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Attack")
	TObjectPtr<USoundBase> AttackSwing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Attack")
	TObjectPtr<USoundBase> AttackHit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Attack")
	TObjectPtr<USoundBase> HeavyAttackSwing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Attack")
	TObjectPtr<USoundBase> HeavyAttackHit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Hit Reaction")
	TArray<TObjectPtr<USoundBase>> LightHits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Hit Reaction")
	TArray<TObjectPtr<USoundBase>> MediumHits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Hit Reaction")
	TObjectPtr<USoundBase> HeavyHit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Defense")
	TObjectPtr<USoundBase> BlockSuccess;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Defense")
	TObjectPtr<USoundBase> GuardBreak;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Defense")
	TObjectPtr<USoundBase> Dodge;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Movement")
	TArray<TObjectPtr<USoundBase>> Footsteps;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Movement")
	TObjectPtr<USoundBase> Jump;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Movement")
	TObjectPtr<USoundBase> Land;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Status")
	TObjectPtr<USoundBase> BurnLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Status")
	TObjectPtr<USoundBase> DanceHealStart;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Preparation")
	TObjectPtr<USoundBase> IntroLand;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Preparation")
	TObjectPtr<USoundBase> FinsOpen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Preparation")
	TObjectPtr<USoundBase> FinsClose;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Preparation")
	TObjectPtr<USoundBase> IdleBreakRoar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Swing")
	TObjectPtr<USoundBase> Swing1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Swing")
	TObjectPtr<USoundBase> Swing2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Swing")
	TObjectPtr<USoundBase> Swing3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Smash")
	TObjectPtr<USoundBase> SmashJump;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Smash")
	TObjectPtr<USoundBase> SmashImpact1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Smash")
	TObjectPtr<USoundBase> SmashImpact2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Smash")
	TObjectPtr<USoundBase> SmashImpact3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Smash")
	TObjectPtr<USoundBase> SmashImpact4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Smash")
	TObjectPtr<USoundBase> SmashImpact5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Rolling Charge")
	TObjectPtr<USoundBase> RollIgnite;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Rolling Charge")
	TObjectPtr<USoundBase> RollLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Rolling Charge")
	TObjectPtr<USoundBase> RollWallHit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Menu")
	TObjectPtr<USoundBase> Focus;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Menu")
	TObjectPtr<USoundBase> GameStart;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Menu")
	TObjectPtr<USoundBase> Quit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Menu")
	TObjectPtr<USoundBase> Retry;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Menu")
	TObjectPtr<USoundBase> ReturnToTitle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Result")
	TObjectPtr<USoundBase> Victory;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Result")
	TObjectPtr<USoundBase> Defeat;
};
