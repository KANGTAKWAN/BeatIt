#include "Boss/BeatItBoss.h"

#include "Boss/BossPatternData.h"
#include "Boss/GA_BossPattern.h"
#include "GAS/BeatItGameplayTags.h"
#include "GAS/BeatItAttributeSet.h"
#include "GAS/BeatItCombat.h"
#include "Characters/BeatItCharacterBase.h"
#include "Music/BeatItMusicSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Characters/BeatItAnimUtils.h"
#include "Animation/AnimSequenceBase.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeatItBoss, Log, All);

ABeatItBoss::ABeatItBoss()
{
	PrimaryActorTick.bCanEverTick = true;

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// 방향은 직접 제어한다(예고 중 추적 → 타격 직전 고정).
	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = false;
	}

	SetupMannequin(1.6f);

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> StaggerAnim(
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Hvy_01.MM_HitReact_Front_Hvy_01"));
	StaggerAnimation = StaggerAnim.Object;
}

void ABeatItBoss::BeginPlay()
{
	Super::BeginPlay();

	GrantPatternAbilities();

	AbilitySystem->AbilityEndedCallbacks.AddUObject(this, &ABeatItBoss::OnAbilityEnded);
	AbilitySystem->RegisterGameplayTagEvent(BeatItTags::State_Stagger, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ABeatItBoss::OnStaggerTagChanged);
	AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBeatItAttributeSet::GetPoiseAttribute())
		.AddUObject(this, &ABeatItBoss::OnPoiseChanged);

	if (UBeatItMusicSubsystem* Music = GetWorld()->GetSubsystem<UBeatItMusicSubsystem>())
	{
		SongRestartedHandle = Music->OnSongRestarted.AddUObject(this, &ABeatItBoss::OnSongRestarted);
	}
}

void ABeatItBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBeatItMusicSubsystem* Music = GetWorld()->GetSubsystem<UBeatItMusicSubsystem>())
	{
		Music->OnSongRestarted.Remove(SongRestartedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ABeatItBoss::GrantPatternAbilities()
{
	for (UBossPatternData* Pattern : Patterns)
	{
		if (!Pattern || PatternHandles.Contains(Pattern))
		{
			continue;
		}
		TSubclassOf<UGameplayAbility> AbilityClass = Pattern->AbilityClass
			? TSubclassOf<UGameplayAbility>(Pattern->AbilityClass)
			: TSubclassOf<UGameplayAbility>(UGA_BossPattern::StaticClass());

		PatternHandles.Add(Pattern, AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, Pattern)));
	}
}

AActor* ABeatItBoss::GetTarget() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

void ABeatItBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AActor* Target = GetTarget();
	UBeatItMusicSubsystem* Music = GetWorld()->GetSubsystem<UBeatItMusicSubsystem>();
	const ABeatItCharacterBase* TargetCharacter = Cast<ABeatItCharacterBase>(Target);
	if (!Target || !Music || !Music->IsSongRunning() || (TargetCharacter && TargetCharacter->IsDead()))
	{
		return;
	}
	if (AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Stagger)
		|| AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Dead))
	{
		return;
	}

	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();

	if (ActivePattern)
	{
		if (!ShouldLockFacing())
		{
			FaceTarget(ToTarget, DeltaSeconds);
		}
		if (bDrawTelegraphDebug && BeatItCombat::ShouldDrawHitboxes())
		{
			DrawTelegraphs();
		}
		return;
	}

	FaceTarget(ToTarget, DeltaSeconds);
	if (!TryStartPattern(Distance))
	{
		Reposition(Distance, ToTarget);
	}
}

bool ABeatItBoss::TryStartPattern(float DistanceToTarget)
{
	TArray<UBossPatternData*> Candidates;
	for (UBossPatternData* Pattern : Patterns)
	{
		if (Pattern && PatternHandles.Contains(Pattern)
			&& DistanceToTarget >= Pattern->MinRange && DistanceToTarget <= Pattern->MaxRange)
		{
			Candidates.Add(Pattern);
		}
	}

	// 다른 후보가 있으면 직전 패턴 연속 사용을 피한다.
	if (Candidates.Num() > 1 && LastPattern)
	{
		Candidates.Remove(LastPattern);
	}

	while (Candidates.Num() > 0)
	{
		const int32 Index = FMath::RandRange(0, Candidates.Num() - 1);
		UBossPatternData* Chosen = Candidates[Index];
		if (AbilitySystem->TryActivateAbility(PatternHandles[Chosen]))
		{
			// 활성화 직후 종료될 수 있으므로(곡 미재생 등) 인스턴스가 살아 있을 때만 기록
			const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(PatternHandles[Chosen]);
			if (Spec && Spec->IsActive())
			{
				ActivePattern = Cast<UGA_BossPattern>(Spec->GetPrimaryInstance());
				LastPattern = Chosen;
				return true;
			}
		}
		Candidates.RemoveAt(Index);
	}
	return false;
}

void ABeatItBoss::Reposition(float DistanceToTarget, const FVector& ToTarget)
{
	// 가장 가까운 사거리 구간으로 이동: 모두 멀면 접근, 모두 가까우면 후퇴.
	float BestDelta = TNumericLimits<float>::Max();
	float MoveSign = 0.f;
	for (const UBossPatternData* Pattern : Patterns)
	{
		if (!Pattern)
		{
			continue;
		}
		if (DistanceToTarget > Pattern->MaxRange && DistanceToTarget - Pattern->MaxRange < BestDelta)
		{
			BestDelta = DistanceToTarget - Pattern->MaxRange;
			MoveSign = 1.f;
		}
		else if (DistanceToTarget < Pattern->MinRange && Pattern->MinRange - DistanceToTarget < BestDelta)
		{
			BestDelta = Pattern->MinRange - DistanceToTarget;
			MoveSign = -1.f;
		}
	}

	if (MoveSign != 0.f && !ToTarget.IsNearlyZero())
	{
		AddMovementInput(ToTarget.GetSafeNormal() * MoveSign, RepositionInputScale);
	}
}

void ABeatItBoss::FaceTarget(const FVector& ToTarget, float DeltaSeconds)
{
	if (ToTarget.IsNearlyZero())
	{
		return;
	}
	const FRotator Current = GetActorRotation();
	const FRotator Desired(0.f, ToTarget.Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpConstantTo(Current, Desired, DeltaSeconds, TurnRateDegPerSec));
}

bool ABeatItBoss::ShouldLockFacing() const
{
	const UBossPatternData* Pattern = ActivePattern ? ActivePattern->GetPattern() : nullptr;
	const UBeatItMusicSubsystem* Music = GetWorld()->GetSubsystem<UBeatItMusicSubsystem>();
	if (!Pattern || !Music)
	{
		return false;
	}

	const double Now = Music->GetCurrentBeat();
	const TArray<FPendingBossHit>& Pending = ActivePattern->GetPendingHits();
	if (Pending.Num() == 0)
	{
		return true; // 후딜 중에는 돌지 않는다
	}
	for (const FPendingBossHit& Hit : Pending)
	{
		if (Hit.TargetBeat - Now <= Pattern->LockFacingBeatsBeforeHit)
		{
			return true;
		}
	}
	return false;
}

void ABeatItBoss::DrawTelegraphs() const
{
	const UBossPatternData* Pattern = ActivePattern ? ActivePattern->GetPattern() : nullptr;
	const UBeatItMusicSubsystem* Music = GetWorld()->GetSubsystem<UBeatItMusicSubsystem>();
	if (!Pattern || !Music)
	{
		return;
	}

	const double Now = Music->GetCurrentBeat();
	for (const FPendingBossHit& Pending : ActivePattern->GetPendingHits())
	{
		if (!Pattern->Hits.IsValidIndex(Pending.HitIndex))
		{
			continue;
		}
		const FBossPatternHit& Hit = Pattern->Hits[Pending.HitIndex];
		const FVector Center = GetActorLocation() + GetActorForwardVector() * Hit.ForwardDistance;
		const double BeatsLeft = Pending.TargetBeat - Now;

		// 남은 박에 따라 색: 멀면 노랑, 1박 이내 주황
		const FColor Color = BeatsLeft <= 1.0 ? FColor::Orange : FColor::Yellow;
		DrawDebugSphere(GetWorld(), Center, Hit.Radius, 12, Color, false, -1.f, 0, 1.f);
		DrawDebugString(GetWorld(), Center + FVector(0, 0, Hit.Radius),
			FString::Printf(TEXT("%s %.2f"), *Hit.DebugLabel.ToString(), BeatsLeft), nullptr, Color, 0.f, true);
	}
}

void ABeatItBoss::OnAbilityEnded(UGameplayAbility* Ability)
{
	if (Ability && Ability == ActivePattern)
	{
		ActivePattern = nullptr;
	}
}

void ABeatItBoss::OnStaggerTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		// 경직: 남은 타격 취소. 경직이 끝나면 Tick에서 새 패턴을 뽑는다.
		const FGameplayTagContainer PatternTags(BeatItTags::Ability_Boss_Pattern);
		AbilitySystem->CancelAbilities(&PatternTags);

		BeatItAnim::FPlayParams Params;
		Params.BlendIn = 0.05f;
		BeatItAnim::Play(this, StaggerAnimation, Params);
	}
}

void ABeatItBoss::DebugStagger(float Seconds)
{
	AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Stagger, 1);
	UE_LOG(LogBeatItBoss, Log, TEXT("경직 %.2fs"), Seconds);

	GetWorldTimerManager().SetTimer(StaggerTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Stagger, 0);
		// 자세 붕괴로 인한 경직이면 자세를 다시 채운다
		if (Attributes->GetPoise() <= 0.f)
		{
			AbilitySystem->SetNumericAttributeBase(UBeatItAttributeSet::GetPoiseAttribute(), Attributes->GetMaxPoise());
		}
	}), FMath::Max(0.01f, Seconds), false);
}

void ABeatItBoss::ResetCombat()
{
	const FGameplayTagContainer PatternTags(BeatItTags::Ability_Boss_Pattern);
	AbilitySystem->CancelAbilities(&PatternTags);
	ActivePattern = nullptr;
	LastPattern = nullptr;

	if (GetWorldTimerManager().IsTimerActive(StaggerTimer))
	{
		GetWorldTimerManager().ClearTimer(StaggerTimer);
		AbilitySystem->SetLooseGameplayTagCount(BeatItTags::State_Stagger, 0);
	}
}

void ABeatItBoss::OnSongRestarted()
{
	ResetCombat();
}

void ABeatItBoss::OnPoiseChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue <= 0.f && !IsDead() && !AbilitySystem->HasMatchingGameplayTag(BeatItTags::State_Stagger))
	{
		UE_LOG(LogBeatItBoss, Log, TEXT("자세 붕괴"));
		DebugStagger(PoiseBreakStaggerSeconds);
	}
}

void ABeatItBoss::ResetForRetry()
{
	ResetCombat();
	Super::ResetForRetry();
}
