#pragma once

#include "NativeGameplayTags.h"

namespace BeatItTags
{
	/** 경직 중. 이 태그가 붙으면 진행 중인 보스 패턴 Ability가 취소된다. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Stagger);
	/** 회피 무적 구간. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodge_Invulnerable);
	/** 플레이어 행동(공격·회피) 실행 중. 이동·다른 행동 입력 차단. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action);
	/** 행동 불가(사망 등). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);

	/** 보스 공격 패턴 Ability 공통 태그. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Boss_Pattern);
}
