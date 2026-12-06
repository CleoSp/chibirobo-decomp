#include "game/xchr.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include <dolphin/pad.h>
#include <math.h>

// todo: cleanup
static inline u8 GameStatus(CGame* game)
{
	return (u8)((game->mDvdStatus || game->mPrevDvdStatus) && game->mDiskOk == 0);
}

// todo: cleanup
static inline u8 InputEnabled(CGame* game)
{
	return (u8)((game->mStatus.mFlags & 1) && !(game->mStatus.mFlags & 0x22) && !GameStatus(game));
}

/**
 * @note Address: 0x800CE120
 * @note Size: 0x214
 */
extern "C" void fn_800CE120(XActHang* action, const CPadOne* pad, f32* movement)
{
	action->mStickPointsAway = 0;
	if (action->mState == XActHang::GRAB_TRANSITION) {
		f32 stick = -(f32)atan2(pad->mStickX, pad->mStickY);
		f32 angle = stick + lbl_8025C400._E5DEC[1] - action->mOwner->mMoveRotate.y;
		angle     = WrapAngle(angle);
		if (!(angle < 0.5235988f || angle > 5.7595863f))
			action->mStickPointsAway = 1;
		*movement = 0.0f;
	} else if (action->mState == XActHang::HANGING) {
		if (InputEnabled(&lbl_8025C400) && lbl_8025C400._5D080 == NULL) {
			if (pad->mTrigger & PAD_BUTTON_A) {
				if (action->mTarget == NULL || (action->mTarget->mStatus.mFlags & 0x400000000ULL)) {
					fn_800CDBA8(action);
					action->mMoveDirection = 0;
				}
				*movement = 0.0f;
			} else if (pad->mTrigger & PAD_BUTTON_B) {
				action->mState         = XActHang::DROP;
				action->mMoveDirection = 0;
				*movement              = 0.0f;
			}
		}
	} else if (action->mState != XActHang::IDLE) {
		*movement = 0.0f;
	}
}

/**
 * @note Address: 0x800CE334
 * @note Size: 0x20
 */
extern "C" void fn_800CE334(XActLift* action, u32 value, BOOL apply)
{
	action->_54 = value;
	if (apply)
		action->mOwner->mPlug._D3C = value | 0x10000;
}
