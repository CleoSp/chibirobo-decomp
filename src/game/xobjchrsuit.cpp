#include "game/xobjchrsuit.h"
#include "game/cgame.h"
#include "game/csound.h"
#include "game/efftrail.h"
#include "game/gmath.h"
#include "game/video.h"
#include <stdlib.h>

extern "C" {
#if defined(VERSION_JP)
extern f32 lbl_8063567C;
extern const Vec lbl_8020AFA0;
#else
extern f32 lbl_8065B264;
extern const Vec lbl_8020A298;
#endif
}

static inline void StartCostumeTrail(EffTrail& trail, const Vec& origin)
{
	trail.mActive = TRUE;
	for (s32 i = 0; i < ARRAY_SIZE(trail.mPoint); ++i) {
		for (s32 j = 0; j < ARRAY_SIZE(trail.mPoint[i]); ++j) {
			EffTrailPoint& point = trail.mPoint[i][j];
			point.mX             = origin.x;
			point.mY             = origin.y;
			point.mZ             = origin.z;
			point.mAmount        = 0.0f;
			const u32 green      = rand() % 156 + 100;
			const u32 red        = rand() % 156 + 100;
			const u32 blue       = rand() % 156 + 100;
			point.mColor         = (red << 24) | (green << 16) | (blue << 8);
			point.mPhase         = 0.0f;
		}
	}

	trail.mPoint[0][0].mAmount = 1.0f;
	const f32 phase            = DEG2RAD * (rand() % 360);
	trail.mPoint[1][0].mAmount = 1.0f;
	trail.mPoint[0][0].mPhase  = phase;
	trail.mPoint[1][0].mPhase  = PI + phase;
}

static inline bool CostumeFadeFinished(const XObjChr& player)
{
	const Vec& speed = player.mColorStep[1].mSpeed;
	return speed.x == 0.0f && speed.y == 0.0f && speed.z == 0.0f;
}

/**
 * @note Address: 0x800B9134
 * @note Size: 0x624
 */
extern "C" void fn_800B9134(XObjChr* player)
{
#if defined(VERSION_JP)
	f32& hiddenFrames = lbl_8063567C;
	const Vec& origin = lbl_8020AFA0;
#else
	f32& hiddenFrames = lbl_8065B264;
	const Vec& origin = lbl_8020A298;
#endif

	switch (player->mSuitChangeStep) {
	case SUIT_CHANGE_FLASH:
		player->vf12C(2, 255, 255, 255, 0.5f);
		StartCostumeTrail(GetPlayerTrailState().mTrail, origin);
		fn_8001E904((CSound*)&lbl_8025C400.mSound, 0x45, 255);
		++player->mSuitChangeStep;
		break;
	case SUIT_CHANGE_WAIT_FLASH:
		if (CostumeFadeFinished(*player))
			++player->mSuitChangeStep;
		break;
	case SUIT_CHANGE_REMOVE:
		if (player->mSuit != 0) {
			fn_800B8850(player);
			player->vf12C(2, 255, 255, 255, 0.0f);
		}
		player->mSuit     = player->mSuitRequest;
		player->mSuitLoad = 1;
		++player->mSuitChangeStep;
		hiddenFrames = 0.5f * FRAME_RATE;
		// fall through
	case SUIT_CHANGE_LOAD:
		hiddenFrames -= 2.0f;
		if (hiddenFrames <= 0.0f)
			hiddenFrames = 0.0f;
		if (!LoadSuitAssets(player) || hiddenFrames != 0.0f)
			break;
		++player->mSuitChangeStep;
		// fall through
	case SUIT_CHANGE_APPEAR: {
		fn_800B7D54(player);
		player->vf12C(2, 255, 255, 255, 0.0f);
		player->vf12C(2, 0, 0, 0, 0.5f);
		const Vec& color = player->mColorStep[0].mValue;
		const u32 packed = ((u32)color.x << 24) | ((u32)color.y << 16) | ((u32)color.z << 8);
		player->vf12C(0, packed >> 24, packed >> 16, packed >> 8, 0.0f);
		++player->mSuitChangeStep;
		break;
	}
	case SUIT_CHANGE_WAIT_APPEAR:
		if (CostumeFadeFinished(*player))
			player->mSuitChangeStep = SUIT_CHANGE_IDLE;
		break;
	}
}
