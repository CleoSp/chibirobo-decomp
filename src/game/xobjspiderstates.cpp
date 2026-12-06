#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/xchr.h"
#include <dolphin/pad.h>
#include <stdlib.h>

extern "C" void fn_800EB928(XObjSpider* spider);

namespace {
const f32 WALK_SPEED           = 0.3f;
const u32 VERTICAL_ONLY        = 0x100;
const u32 DESCENT_FLAGS        = 0x40 | XObjSpider::DRAW_DESCENT_LINE | VERTICAL_ONLY;
const u32 USES_ACTIVE_SLOT     = 0x100000;
const u32 SCRIPT_START_DESCENT = 0x200000;
const s32 ACTIVE_STATE         = 4;
const u32 DPAD_LEFT            = 0x01;
const u32 DPAD_RIGHT           = 0x02;
const u32 DPAD_DOWN            = 0x04;
const u32 DPAD_UP              = 0x08;
const s32 DESCENT_SOUND        = 0x131;

inline void PlayAnimation(XObjSpider* spider, s32 id, BOOL force = FALSE)
{
	spider->SetAnim(id, force, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
}

inline f32 CurrentFrame(XObjSpider* spider)
{
	HSD_AObj* animation = GetAObj(spider->mJObj);
	return animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
}

inline bool AnimationEnding(XObjSpider* spider, u32 frames)
{
	HSD_AObj* animation = GetAObj(spider->mJObj);
	const f32 endFrame  = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
	return endFrame - (f32)frames <= CurrentFrame(spider);
}

inline bool AtWalkSoundFrame(XObjSpider* spider, f32 marker)
{
	const f32 current = CurrentFrame(spider);
#if defined(VERSION_PAL)
	return marker <= current && (spider->mAnimStartFrame <= marker || spider->mAnimStartFrame > current);
#else
	return marker == current;
#endif
}

inline f32 TravelHeading(const XObjSpider* spider)
{
	return (f32)atan2(spider->mTravelTarget.x - spider->mMoveTranslate.x, spider->mTravelTarget.z - spider->mMoveTranslate.z);
}

inline f32 TravelDistance(const XObjSpider* spider)
{
	const f32 x = spider->mTravelTarget.x - spider->mMoveTranslate.x;
	const f32 y = spider->mTravelTarget.y - spider->mMoveTranslate.y;
	const f32 z = spider->mTravelTarget.z - spider->mMoveTranslate.z;
	return sqrtf(z * z + (x * x + y * y));
}

bool CanDescendNearPlayer(const CGame& game, const XObjSpider* spider, const Vec& playerPos)
{
	const f32 x = playerPos.x - spider->mMoveTranslate.x;
	f32 distance;
	if (spider->mCarryMode == 3) {
		const f32 y = playerPos.y - spider->mMoveTranslate.y;
		distance    = sqrtf(x * x + y * y);
	} else {
		const f32 z = playerPos.z - spider->mMoveTranslate.z;
		distance    = sqrtf(z * z + x * x);
	}
	if (!(distance <= 68.0f) || !(game.mStatus.mFlags & 1) || (game.mStatus.mFlags & 0x22)
	    || ((game.mDvdStatus != 0 || game.mPrevDvdStatus != 0) && !game.mDiskOk) || game._5D080 != NULL) {
		return false;
	}

	const XObjPool& pool = game.mPools[14];
	s32 active           = 0;
	for (s32 i = 0; i < 16; ++i) {
		const XObjSpider* other = (const XObjSpider*)(pool.mObjects + i * pool.mStride);
		if ((other->mStatus.mFlags & 1) && other->mFlags.Check(USES_ACTIVE_SLOT)) {
			++active;
		}
	}
	return active < 10;
}
} // namespace

/**
 * @note Address: 0x800EBE20
 * @note Size: 0xAF8
 */
extern "C" void fn_800EBE20(XObjSpider* spider, u32 frames)
{
	CPad pad(0);
	if (pad.mPad->mTrigger & PAD_TRIGGER_R) {
		spider->mPhase = 0;
		spider->mSpeed = 0.0f;
		spider->mMoveTranslate.Set(spider->mHome);
		PlayAnimation(spider, 1);
		spider->mFlags.mFlags &= ~VERTICAL_ONLY;
	}

	switch (spider->mPhase) {
	case 0:
		if (pad.mPad->mTrigger & PAD_BUTTON_B) {
			const u32 buttons = pad.mPad->mButton;
			Vec target        = spider->mHome;
			if (buttons & DPAD_UP) {
				target.z -= 60.0f;
			} else if (buttons & DPAD_DOWN) {
				target.z += 60.0f;
			} else if (buttons & DPAD_LEFT) {
				target.x -= 60.0f;
			} else if (buttons & DPAD_RIGHT) {
				target.x += 60.0f;
			} else {
				break;
			}
			spider->mTravelTarget = target;
			PlayAnimation(spider, 2);
			++spider->mPhase;
			spider->mSpeed   = WALK_SPEED;
			spider->mHeading = PI;
		}
		break;
	case 1:
		spider->mHeading = TravelHeading(spider);
		if (TravelDistance(spider) < 20.0f) {
			++spider->mPhase;
			PlayAnimation(spider, 4);
		}
		break;
	case 2:
		spider->mHeading = TravelHeading(spider);
		if (TravelDistance(spider) < 1.0f) {
			spider->mFlags.mFlags |= VERTICAL_ONLY;
			spider->mSpeed = 0.0f;
		}
		if (AnimationEnding(spider, frames)) {
			spider->mFlags.mFlags |= VERTICAL_ONLY;
			spider->mSpeed = 0.0f;
			++spider->mPhase;
			PlayAnimation(spider, 5);
			spider->mSpeed = WALK_SPEED;
		}
		break;
	case 3:
		if (spider->mMoveTranslate.y >= 80.0f) {
			++spider->mPhase;
			spider->mSpeed = -WALK_SPEED;
		}
		break;
	case 4:
		if (spider->mMoveTranslate.y <= spider->mHome.y + 20.0f) {
			++spider->mPhase;
			spider->mMoveTranslate.y = 0.0f;
			spider->mFlags.mFlags &= ~VERTICAL_ONLY;
			spider->mTravelTarget = spider->mHome;
			PlayAnimation(spider, 2);
			spider->mSpeed = WALK_SPEED;
		}
		break;
	case 5: {
		spider->mHeading   = TravelHeading(spider);
		const bool arrived = TravelDistance(spider) < 1.0f;
		if (arrived) {
			spider->mSpeed = 0.0f;
		}
		if (AnimationEnding(spider, frames) && arrived) {
			spider->mPhase = 0;
			PlayAnimation(spider, 1);
		}
		break;
	}
	}
}

/**
 * @note Address: 0x800EC918
 * @note Size: 0x4
 */
// The original state table includes this idle callback.
extern "C" void fn_800EC918(XObjSpider*, u32)
{
}

/**
 * @note Address: 0x800EC91C
 * @note Size: 0x988 (US)
 */
extern "C" void fn_800EC91C(XObjSpider* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	switch (spider->mPhase) {
	case 0:
		PlayAnimation(spider, 12);
		spider->mSpeed = 0.0f;
		++spider->mPhase;
		break;
	case 1:
		if (AnimationEnding(spider, frames)) {
			PlayAnimation(spider, 8);
			spider->mTravelTarget.x = spider->mHome.x;
			spider->mTravelTarget.y = spider->mMoveTranslate.y;
			spider->mTravelTarget.z = spider->mHome.z;
			spider->mHeading        = PI + TravelHeading(spider);
			spider->mSpeed          = -0.5f;
			++spider->mPhase;
		}
		break;
	case 2: {
		if (AtWalkSoundFrame(spider, 1.0f) || AtWalkSoundFrame(spider, 15.0f)) {
			fn_800EB928(spider);
		}
		const f32 x = spider->mTravelTarget.x - spider->mMoveTranslate.x;
		const f32 z = spider->mTravelTarget.z - spider->mMoveTranslate.z;
		if (sqrtf(z * z + x * x) <= 2.0f) {
			spider->mSpeed = 0.0f;
			if (AnimationEnding(spider, frames)) {
				PlayAnimation(spider, 1);
				if (game._5D080 == NULL) {
					spider->SetState(ACTIVE_STATE);
				} else {
					++spider->mPhase;
				}
			}
		}
		break;
	}
	case 3:
		if (game._5D080 == NULL) {
			spider->SetState(ACTIVE_STATE);
		}
		break;
	}
}

/**
 * @note Address: 0x800ED2A4
 * @note Size: 0xC40
 */
extern "C" void fn_800ED2A4(XObjSpider* spider, u32 frames)
{
	CGame& game         = lbl_8025C400;
	const Vec playerPos = game.mPlayer->mMoveTranslate;
	CPad pad(0);

	switch (spider->mPhase) {
	case 0:
		spider->mCounter = rand() % 30;
		spider->mPhase   = 10;
		break;
	case 1: {
		++spider->mCounter;
		const f32 angle          = DEG2RAD * ((spider->mCounter * 4) % 360);
		const f32 sway           = 8.0f * (f32)sin(angle);
		spider->mMoveTranslate.x = (spider->mHome.x + sway) - 4.0f;
		const bool descend
		    = spider->_25C == 11 ? spider->mFlags.Check(SCRIPT_START_DESCENT) : CanDescendNearPlayer(game, spider, playerPos);
		if (descend) {
			fn_8001E904((CSound*)&game.mSound, DESCENT_SOUND, 255);
			spider->mFlags.mFlags |= USES_ACTIVE_SLOT;
			++spider->mPhase;
			PlayAnimation(spider, 16);
			spider->mSpeed = -1.6f;
		}
		break;
	}
	case 2:
		if (spider->mMoveTranslate.y < spider->mHome.y + 20.0f) {
			fn_8001E660((CSound*)&game.mSound, DESCENT_SOUND);
			++spider->mPhase;
			PlayAnimation(spider, 18);
			spider->mHeading       = TravelHeading(spider);
			spider->mTargetHeading = spider->mHeading;
			spider->mSpeed         = 0.0f;
		}
		break;
	case 3:
		if (AnimationEnding(spider, frames)) {
			++spider->mPhase;
			PlayAnimation(spider, 19);
			spider->mHeading       = TravelHeading(spider);
			spider->mTargetHeading = spider->mHeading;
			spider->mSpeed         = -0.5f;
		}
		break;
	case 4:
		if (spider->mMoveTranslate.y < spider->mHome.y + 8.0f) {
			++spider->mPhase;
			PlayAnimation(spider, 20);
			fn_8001E904((CSound*)&game.mSound, 0x128, 255);
		}
		break;
	case 5:
		if (spider->mMoveTranslate.y < spider->mHome.y) {
			spider->mMoveTranslate.y = spider->mHome.y;
			spider->mSpeed           = 0.0f;
		}
		if (AnimationEnding(spider, frames)) {
			spider->mFlags.mFlags &= ~DESCENT_FLAGS;
			PlayAnimation(spider, 1);
			spider->mFlags.mFlags &= ~0x8000U;
			spider->ClaimFreeModelSlot();
			spider->SetState(ACTIVE_STATE);
		}
		break;
	case 6:
		if (pad.mPad->mTrigger & PAD_BUTTON_B) {
			spider->mFlags.mFlags    = DESCENT_FLAGS;
			spider->mMoveTranslate.y = spider->mHome.y + 48.0f;
			spider->mPhase           = 0;
		}
		break;
	case 10:
		if (--spider->mCounter < 0) {
			spider->mCounter = rand() % 30;
			PlayAnimation(spider, 17, TRUE);
			spider->mPhase = 1;
		}
		break;
	}
}
