#include "Animation/BIAnimNotify_Sound.h"

#include "Character/BICharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIAnimationSound, Log, All);

void UBIAnimNotify_Sound::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	ABICharacterBase* Owner = MeshComp ? Cast<ABICharacterBase>(MeshComp->GetOwner()) : nullptr;
	if (!Owner)
	{
#if WITH_EDITOR
		// 애니메이션 에디터에서 타이밍을 귀로 맞출 수 있게 한다.
		if (Sound && MeshComp && MeshComp->GetWorld() && MeshComp->GetWorld()->WorldType == EWorldType::EditorPreview)
		{
			UGameplayStatics::PlaySound2D(MeshComp, Sound);
		}
#endif
		return;
	}
	// 리타기팅 메시에서 같은 노티파이가 전달돼도 원본 메시만 재생한다.
	if (Owner->GetMesh() != MeshComp || Owner->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!Owner->AcceptSoundNotify(Slot))
	{
		return;
	}

	USoundBase* Played = Sound ? Sound.Get()
		: Owner->SoundSlots ? Owner->SoundSlots->ResolveAnimationSound(Slot) : nullptr;
	UE_LOG(LogBIAnimationSound, Verbose, TEXT("%s on %s: %s"), *GetNotifyName_Implementation(),
		*Owner->GetName(), *GetNameSafe(Played));
	UGameplayStatics::PlaySoundAtLocation(Owner, Played, Owner->GetActorLocation());
}

FString UBIAnimNotify_Sound::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("BI Sound: %s"), Sound ? *Sound->GetName()
		: *StaticEnum<EBIAnimationSound>()->GetNameStringByValue(static_cast<int64>(Slot)));
}
