#include "Animation/BIAnimNotify_Sound.h"

#include "Character/BICharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimNotifyQueue.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogBIAnimationSound, Log, All);

void UBIAnimNotify_Sound::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	ABICharacterBase* Owner = MeshComp ? Cast<ABICharacterBase>(MeshComp->GetOwner()) : nullptr;
	// 리타기팅 메시에서 같은 노티파이가 전달돼도 원본 메시만 재생한다.
	if (!Owner || Owner->GetMesh() != MeshComp || !Owner->SoundSlots || Owner->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const auto* Context = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
	if (!Owner->AcceptSoundNotify(Slot, Context ? Context->MontageInstanceID : INDEX_NONE))
	{
		return;
	}

	USoundBase* Sound = Owner->SoundSlots->ResolveAnimationSound(Slot);
	UE_LOG(LogBIAnimationSound, Verbose, TEXT("%s on %s: %s"), *GetNotifyName_Implementation(),
		*Owner->GetName(), *GetNameSafe(Sound));
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(Owner, Sound, Owner->GetActorLocation());
	}
}

FString UBIAnimNotify_Sound::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("BI Sound: %s"), *StaticEnum<EBIAnimationSound>()->GetNameStringByValue(static_cast<int64>(Slot)));
}
