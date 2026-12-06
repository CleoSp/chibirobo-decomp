#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/gmath.h"

extern "C" {
#include <sysdolphin/rumble.h>

extern u32 lbl_8065B2B8;
extern XObjSpider::Func lbl_8022AC50[10];
void fn_800F1B10(XObjSpider* spider, u32 frames);
void fn_800F1068(XObjSpider* spider, u32 frames);
}

namespace {
const u64 ENABLE_RUMBLE    = 0x0000000800000000ULL;
const u64 SUSPEND_OBJECTS  = 0x400;
const u64 VISIBLE          = 0x10000;
const u32 STEP_HEIGHT      = 0x8;
const u32 VERTICAL_ONLY    = 0x100;
const u32 SUSPEND_MOVEMENT = 0x08000000;
} // namespace

/**
 * @note Address: 0x800F31E0
 * @note Size: 0x55C
 */
extern "C" void fn_800F31E0(XObjSpider* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	switch (spider->mRumbleState) {
	case 1:
		if (game.mStatus.mFlags & ENABLE_RUMBLE) {
			if (game.mPadOne[0].mConnected) {
				HSD_PadRumbleOn(game.mPadOne[0].mPort);
			}
			spider->mRumbleTicks = 24U / frames;
			++spider->mRumbleState;
		} else {
			spider->mRumbleState = 0;
		}
		break;
	case 2:
		if (--spider->mRumbleTicks < 0) {
			if (game.mPadOne[0].mConnected) {
				HSD_PadRumbleOffN(game.mPadOne[0].mPort);
			}
			if (game.mPadOne[0].mConnected) {
				HSD_PadRumbleRemove(game.mPadOne[0].mPort);
			}
			spider->mRumbleState = 0;
		}
		break;
	}

	if (game.mStatus.mFlags & SUSPEND_OBJECTS) {
		return;
	}
	if (spider->_258 == 0) {
		fn_800EA780(&lbl_8065B2B8, frames);
	}
	if (!(spider->mStatus.mFlags & VISIBLE) && spider->mState != 1) {
		return;
	}

	spider->UpdateAnimSound();
	fn_800F1B10(spider, frames);
	if (!(spider->mFlags.mFlags & SUSPEND_MOVEMENT)) {
		(spider->*lbl_8022AC50[spider->mState])(frames);
		CVec step;
		// Wall movement keeps one horizontal coordinate fixed and uses the other axis for travel.
		switch (spider->mCarryMode) {
		case 4:
		case 5:
			spider->mMoveTranslate.x = spider->mWallAnchor.x;
			step.x                   = 0.0f;
			step.y                   = spider->mSpeed * (f32)sin(spider->mHeading);
			step.z                   = spider->mSpeed * (f32)cos(spider->mHeading);
			spider->mMoveRotate.z    = spider->mCarryMode == 4 ? -HALF_PI : HALF_PI;
			spider->SetRotateY(spider->mHeading, spider->mTurnSpeed);
			break;
		case 2:
		case 3:
			spider->mMoveTranslate.z = spider->mWallAnchor.z;
			step.y                   = spider->mSpeed * (f32)sin(spider->mHeading);
			step.x                   = spider->mSpeed * (f32)cos(spider->mHeading);
			step.z                   = 0.0f;
			if (spider->mCarryMode == 2) {
				spider->mMoveRotate.x = -HALF_PI;
				spider->mMoveRotate.z = spider->mHeading - HALF_PI;
			} else {
				spider->mMoveRotate.x = HALF_PI;
				spider->mMoveRotate.z = HALF_PI + spider->mHeading;
			}
			break;
		default:
			if (spider->mFlags.mFlags & VERTICAL_ONLY) {
				step.Set(0.0f, spider->mSpeed, 0.0f);
			} else {
				if (spider->mFlags.mFlags & STEP_HEIGHT) {
					spider->mMoveTranslate.y += spider->mHeightStep;
				} else {
					spider->mMoveTranslate.y = spider->mHome.y;
				}
				step.x = spider->mSpeed * (f32)sin(spider->mHeading);
				step.z = spider->mSpeed * (f32)cos(spider->mHeading);
				step.y = 0.0f;
			}
			spider->SetRotateY(spider->mHeading, spider->mTurnSpeed);
			break;
		}
		const CVec next = spider->mMoveTranslate + step * (f32)frames;
		spider->mMoveTranslate.Set(next);
		spider->mMoveTranslate.SetTarget(next);
		spider->SetPos(spider->mMoveTranslate, 0);
	}

#if defined(VERSION_PAL)
	HSD_AObj* animation     = GetAObj(spider->mJObj);
	spider->mAnimStartFrame = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
#endif
	fn_80090ED4(spider, frames);
	fn_800EAF18(&spider->mCarry, spider->mSlot, frames, 0);
	fn_800F1068(spider, frames);
}
