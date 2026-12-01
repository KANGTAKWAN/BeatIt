#include "GAS/BeatItGameplayTags.h"

namespace BeatItTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Stagger, "State.Stagger", "경직 중");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodge_Invulnerable, "State.Dodge.Invulnerable", "회피 무적 구간");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Action, "State.Action", "플레이어 행동 실행 중");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "사망");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Boss_Pattern, "Ability.Boss.Pattern", "보스 공격 패턴");
}
