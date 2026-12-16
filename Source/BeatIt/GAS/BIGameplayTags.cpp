#include "GAS/BIGameplayTags.h"

namespace BITags
{
	UE_DEFINE_GAMEPLAY_TAG(Event_Dance_Start, "Event.Dance.Start");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Attack, "Ability.Attack", "공격 Ability 공통(서로 막기)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Dodge, "Ability.Dodge", "회피 Ability(공격 중에는 막힘)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Block, "Ability.Block", "막기 Ability(공격·회피 중에는 막힘, 회피가 취소시킴)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Attacking, "State.Attacking", "공격 중: 이동 입력 무시");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Blocking, "State.Blocking", "막기 자세: 정면 피해 감소 + 스태미나 소모");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "무적: 피해 GE가 적용되지 않음");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller: 피해량(GE_Damage)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Damage_Unblockable, "Effect.Damage.Unblockable", "막기 피해 감소와 스태미나 비용을 적용하지 않는 피해");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_Hit, "Event.Attack.Hit", "공격 타격 프레임(AnimNotify)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_Input, "Event.Attack.Input", "공격 중 공격 키 재입력(콤보 연결)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_Next, "Event.Attack.Next", "다음 타로 넘어갈 시점(AnimNotify)");
}
