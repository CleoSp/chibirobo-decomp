#include "game/xobjarmy.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/xchr.h"

extern "C" {
#include <dolphin/mtx/vec.h>

extern s32 lbl_8065B2A4;
extern s32 lbl_8065B2A8;
}

namespace {
inline void FireAtTarget(XObjArmy* army)
{
	for (u32 i = 0; i < ARRAY_SIZE(army->mShots); ++i) {
		XObjArmyShot& shot = army->mShots[i];
		if (shot.mActive) {
			continue;
		}

		const Vec position  = army->mMoveTranslate;
		const CVec velocity = army->mShotTarget - position;
		const bool quiet    = (army->mFlags.mFlags & XObjArmy::QUIET_SHOTS) != 0;
		shot.mActive        = 1;
		shot.mLife          = 120;
		shot.mPos.x         = position.x;
		shot.mPos.y         = position.y + 6.0f;
		shot.mPos.z         = position.z;
		shot.mVel.x         = velocity.x;
		shot.mVel.y         = velocity.y;
		shot.mVel.z         = velocity.z;
		PSVECNormalize(&shot.mVel, &shot.mVel);
		shot.mSpeed = 3.0f;
		shot.mPhase = 0;

		if (!quiet) {
			if (lbl_8065B2A4 < 0 || lbl_8065B2A4 >= 4) {
				lbl_8065B2A4 = 0;
			}
			fn_8001E904((CSound*)&lbl_8025C400.mSound, 0x110012 + lbl_8065B2A4, 255);
			++lbl_8065B2A4;
		}
		return;
	}
}

inline void BeginDefeatAnimation(XObjArmy* army, s32 animation, f32 speed)
{
	army->mFlags.mFlags |= XObjArmy::IGNORE_HITS;
	++lbl_8065B2A8;
	const f32 heading   = XObjArmy::FacingAngle(lbl_8025C400.mPlayer->mMoveTranslate, army->mMoveTranslate) - 2.0f * HALF_PI;
	const CVec position = army->mMoveTranslate;
	army->SetAnim(animation, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
	army->SetRotateY(heading, 1.0f);
	army->SetMoveDir(position, speed);
}
} // namespace

/**
 * @note Address: 0x800E77F4
 * @note Size: 0x5E8
 */
extern "C" void fn_800E77F4(XObjArmy* army)
{
	switch (army->mStep) {
	case 0:
		army->SetAnim(9, TRUE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		army->SetRotateY(XObjArmy::FacingAngle(army->mMoveTranslate, army->mShotTarget), 1.0f);
		++army->mStep;
		break;
	case 1:
		if (20.0f <= army->CurrentFrame()) {
			FireAtTarget(army);
			++army->mStep;
		}
		break;
	case 2: {
		const f32 end = army->EndFrame();
		if (end <= army->CurrentFrame() + 2.0f) {
			army->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			army->mNext = 0;
			army->mStep = 0;
			army->mFunc = NULL;
		}
		break;
	}
	}
}

/**
 * @note Address: 0x800E7DDC
 * @note Size: 0x3C4
 */
extern "C" void fn_800E7DDC(XObjArmy* army)
{
	switch (army->mStep) {
	case 0:
		BeginDefeatAnimation(army, 19, 0.5f);
		++army->mStep;
		break;
	case 1: {
		const f32 end = army->EndFrame();
		if (end <= army->CurrentFrame()) {
			army->SetMoveDir(army->mMoveTranslate, 1.0f);
			++army->mStep;
		}
		break;
	}
	}
}

/**
 * @note Address: 0x800E81A0
 * @note Size: 0x3C4
 */
extern "C" void fn_800E81A0(XObjArmy* army)
{
	switch (army->mStep) {
	case 0:
		BeginDefeatAnimation(army, 10, 0.1f);
		++army->mStep;
		break;
	case 1: {
		const f32 end = army->EndFrame();
		if (end <= army->CurrentFrame()) {
			army->SetMoveDir(army->mMoveTranslate, 0.0f);
			++army->mStep;
		}
		break;
	}
	}
}
