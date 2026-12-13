#include "Title/BIArenaPreloadSubsystem.h"

#include "Boss/BIBossAIController.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Rhythm/BIRhythmSubsystem.h"

void UBIArenaPreloadSubsystem::Preload()
{
	// 게임 모드가 플레이어 BP를, 보스 BP가 메시와 애니메이션 BP를 참조한다.
	TArray<FSoftObjectPath> Assets = {
		FSoftObjectPath(TEXT("/Game/BeatIt/Blueprints/BP_BIBoss.BP_BIBoss_C")),
		FSoftObjectPath(TEXT("/Game/BeatIt/Blueprints/BP_BIGameMode.BP_BIGameMode_C")),
		FSoftObjectPath(TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray.MI_PrototypeGrid_Gray")),
		FSoftObjectPath(TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark.MI_PrototypeGrid_TopDark"))
	};
	GetDefault<ABIBossAIController>()->AppendPreparationAssets(Assets);
	const FSoftObjectPath Music = GetDefault<UBIRhythmSubsystem>()->GetMusicPath();
	if (Music.IsValid())
	{
		Assets.Add(Music);
	}
	Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Assets));
}

void UBIArenaPreloadSubsystem::Release()
{
	Handle.Reset();
}
