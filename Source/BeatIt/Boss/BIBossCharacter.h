#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "Character/BICharacterBase.h"
#include "BIBossCharacter.generated.h"

class UBIBossAttackAbility;

/** 보스 캐릭터의 이동 설정과 체력 HUD 연결을 담당한다. */
UCLASS()
class BEATIT_API ABIBossCharacter : public ABICharacterBase
{
	GENERATED_BODY()

public:
	ABIBossCharacter();

	FGameplayAbilitySpecHandle PrepareAttackAbility();
	FGameplayAbilitySpecHandle TryActivatePreparedAttack();

protected:
	virtual void BeginPlay() override;
	virtual void InitAbilitySystem() override;

private:
	void ConfigureMovement();
	void ConnectHealthToHUD();

	UPROPERTY(EditDefaultsOnly, Category = "BI|Attack")
	TArray<TSubclassOf<UBIBossAttackAbility>> AttackAbilityClasses;

	FGameplayAbilitySpecHandle PreparedAttackHandle;
};
