#include "GAS/BIGameplayTags.h"

namespace BITags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Attack, "Ability.Attack", "공격 Ability 공통(서로 막기)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Dodge, "Ability.Dodge", "회피 Ability(공격 중에는 막힘)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "무적: 피해 GE가 적용되지 않음");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller: 피해량(GE_Damage)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_Hit, "Event.Attack.Hit", "공격 타격 프레임(AnimNotify)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_Input, "Event.Attack.Input", "공격 중 공격 키 재입력(콤보 연결)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_Next, "Event.Attack.Next", "다음 타로 넘어갈 시점(AnimNotify)");
}
