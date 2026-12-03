#pragma once

#include "NativeGameplayTags.h"

/** C++에서 만드는 GameplayTag. 엔진 시작 시 자동 등록되어 에디터 태그 목록에도 보인다. */
namespace BITags
{
	/** 공격 Ability(약·강) 공통 태그. 공격 중에는 이 태그의 다른 Ability가 막힌다(BlockAbilitiesWithTag). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack);

	/** 회피 Ability 태그. 공격 Ability가 이 태그도 막아 공격 중에는 회피할 수 없다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Dodge);

	/** 붙어 있는 동안 피해를 받지 않는다. GE_Damage의 Target Tag Requirements(Ignore)가 이 태그를 본다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);

	/** GE_Damage의 SetByCaller 이름표: 이 태그로 피해량을 넘긴다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);

	/** 공격 몽타주의 타격 프레임에서 AnimNotify가 보내는 이벤트. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Hit);

	/** 공격 중에 공격 키를 다시 눌렀다(다음 타 연결). 캐릭터가 ASC로 보낸다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Input);

	/** 다음 타로 넘어갈 시점. 공격 몽타주 각 섹션의 회수 동작 중에 AnimNotify가 보낸다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Next);
}
