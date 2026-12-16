#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BISoundSlots.generated.h"

class USoundBase;

/**
 * 여러 애니메이션이 함께 쓰는 효과음. 애니메이션 하나에서만 쓰는 클립(보스 공격·등장·포효 등)은
 * 노티파이의 Sound로 직접 지정한다. 명중 판정, 반복음, UI는 제외한다.
 */
UENUM(BlueprintType)
enum class EBIAnimationSound : uint8
{
	None,
	AttackSwing,
	HeavyAttackSwing,
	Damage,
	Dodge,
	Footsteps,
	Jump,
	BossFootsteps
};

/** 공용 효과음 설정. 비어 있는 슬롯은 소리를 재생하지 않는다. 변형 무작위 선택은 MetaSound가 맡는다. */
UCLASS(BlueprintType)
class BEATIT_API UBISoundSlots : public UDataAsset
{
	GENERATED_BODY()

public:
	USoundBase* ResolveAnimationSound(EBIAnimationSound Slot) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Attack")
	TObjectPtr<USoundBase> AttackSwing;

	/** 플레이어 공격이 보스에게 맞았을 때(맞은 위치에서). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Attack")
	TObjectPtr<USoundBase> Hit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Attack")
	TObjectPtr<USoundBase> HeavyAttackSwing;

	/** 플레이어가 맞았을 때. 피격 몽타주(약·중·강) 모두 같은 소리를 쓴다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Hit Reaction")
	TObjectPtr<USoundBase> Damage;

	/** 막기를 시작할 때 한 번. 막기가 끝나면 페이드아웃한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Defense")
	TObjectPtr<USoundBase> BlockStart;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Defense")
	TObjectPtr<USoundBase> BlockSuccess;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Defense")
	TObjectPtr<USoundBase> Dodge;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Movement")
	TObjectPtr<USoundBase> Footsteps;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Movement")
	TObjectPtr<USoundBase> Jump;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Status")
	TObjectPtr<USoundBase> BurnTick;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Movement")
	TObjectPtr<USoundBase> BossFootsteps;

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
