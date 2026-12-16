#pragma once

#include "NativeGameplayTags.h"

/** C++에서 만드는 GameplayTag. 엔진 시작 시 자동 등록되어 에디터 태그 목록에도 보인다. */
namespace BITags
{
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Dance_Start);
	/** 공격 Ability(약·강) 공통 태그. 공격 중에는 이 태그의 다른 Ability가 막힌다(BlockAbilitiesWithTag). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack);

	/** 회피 Ability 태그. 공격 Ability가 이 태그도 막아 공격 중에는 회피할 수 없다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Dodge);

	/** 막기 Ability 태그. 공격·회피 중에는 막히고, 회피가 시작되면 취소된다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Block);

	/** 공격 중. 붙어 있는 동안 이동 입력을 무시한다(ABIPlayerCharacter::Move). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);

	/** 막기 자세 중. 붙어 있는 동안 정면 피해를 줄이고 스태미나를 쓴다(UBIAttributeSet::PreGameplayEffectExecute → UBIBlockAbility::TryBlock). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Blocking);

	/** 붙어 있는 동안 피해를 받지 않는다. GE_Damage의 Target Tag Requirements(Ignore)가 이 태그를 본다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);

	/** GE_Damage의 SetByCaller 이름표: 이 태그로 피해량을 넘긴다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Damage_Unblockable);

	/** 공격 몽타주의 타격 프레임에서 AnimNotify가 보내는 이벤트. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Hit);

	/** 공격 중에 공격 키를 다시 눌렀다(다음 타 연결). 캐릭터가 ASC로 보낸다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Input);

	/** 다음 타로 넘어갈 시점. 공격 몽타주 각 섹션의 회수 동작 중에 AnimNotify가 보낸다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Next);
}
