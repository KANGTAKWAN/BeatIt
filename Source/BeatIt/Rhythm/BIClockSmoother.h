#pragma once

#include "CoreMinimal.h"

/**
 * 계단처럼 뛰는 시계를 프레임마다 고르게 흐르게 다듬는다 (계산만, 엔진을 모른다). 리듬 고스톱의 FRGClockSmoother와 같다.
 *
 * Quartz 시계는 오디오를 한 묶음(1024샘플, 약 21ms) 처리할 때마다 한꺼번에 갱신된다. 그대로 쓰면 "박을 지났는가"를
 * 최대 한 묶음 늦게 알게 된다(측정: 보스 타격 판정 0~21.2 ms 늦음). 그래서 "시계 - 실제 시각"의 위쪽 끝(갱신 바로 그때의 값)을
 * 따라가는 차이 하나를 두고 실제 시각에 더한다.
 *   - 갱신을 늦게 볼수록 표본(시계 - 실제 시각)이 작아지므로, 큰 쪽을 따른다.
 *   - 차이는 아주 천천히(DecayPerSecond) 줄여, 오디오 시계와 실제 시각이 조금씩 벌어져도 따라간다.
 *   - 표본이 ResyncSeconds 넘게 작아졌으면(오디오가 멈췄다 다시 감, 시계를 새로 시작) 새로 맞춘다.
 *   - 시계가 멈추면(오디오 끊김) 마지막 갱신 뒤 StallSeconds에서 멈춘다. 다시 갱신되면 이어 간다.
 */
struct BEATIT_API FBIClockSmoother
{
	static constexpr double DecayPerSecond = 0.005;
	static constexpr double ResyncSeconds = 0.1;
	static constexpr double StallSeconds = 0.1;

	/** Clock: 지금 읽은 시계 값(초), Now: 지금 실제 시각(초). 고르게 이은 시계 값을 돌려준다. */
	double Smooth(double Clock, double Now);

	/** 처음부터 다시 맞춘다 (시계를 새로 시작할 때). */
	void Reset() { *this = FBIClockSmoother(); }

private:
	double LastClockSeconds = -1.0;
	double LastClockRealSeconds = 0.0;
	bool bHasClockOffset = false;
	double ClockOffset = 0.0;
	double ClockOffsetDecayTime = 0.0;
};
