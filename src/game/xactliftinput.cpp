#include "game/cgame.h"
#include "game/cpadone.h"
#include "game/xchr.h"
#include <dolphin/pad.h>

enum LiftInputState {
	LIFT_IDLE             = 0,
	LIFT_CARRYING         = 4,
	LIFT_PUT_DOWN         = 6,
	LIFT_PUT_AWAY_TOOL    = 19,
	LIFT_BRUSH_BEGIN      = 27,
	LIFT_BRUSH_USE        = 28,
	LIFT_MUG_BEGIN        = 31,
	LIFT_MUG_USE          = 32,
	LIFT_MUG_FINISH       = 33,
};

static inline bool CanReadLiftInput(const CGame& game)
{
	return (game.mStatus.mFlags & 1) && !(game.mStatus.mFlags & 0x22)
	    && !((game.mDvdStatus != 0 || game.mPrevDvdStatus != 0) && !game.mDiskOk);
}

/**
 * @note Address: 0x800D4368
 * @note Size: 0x48C
 */
extern "C" void fn_800D4368(XActLift* action, const CPadOne* pad, f32* movement)
{
	CGame& game = lbl_8025C400;
	const s32 state = action->mState;
	if (state == LIFT_CARRYING) {
		const XObjChr* player = action->mOwner;
		if (player->mJump.mState != 0 || player->mHang.mState != 0 || !CanReadLiftInput(game)
		    || (game.mStatus.mFlags & 0x100) || game._5D080 != NULL)
			return;

		const s32 anim = player->mAnimId;
		if (anim == 0x895 || anim == 0x8AE || anim == 0x8AF) {
			*movement = 0.0f;
			return;
		}

		XObj* held = action->mTarget;
		if (pad->mTrigger & PAD_BUTTON_A) {
			if (held == NULL)
				return;
			const s32 pool = held->GetPool();
			if (pool == 8)
				return;
			if (player->mProbeContact >= 0 && (game.GetObject(player->mProbeContact)->mStatus.mFlags & 0x20)) {
				*movement = 0.0f;
				return;
			}
			if (pool == 24)
				return;
			action->mState = LIFT_PUT_DOWN;
			*movement = 0.0f;
		} else if (pad->mTrigger & PAD_BUTTON_B) {
			if (held != NULL) {
				if (held->GetPool() != 8)
					action->mState = LIFT_PUT_DOWN;
				else if (player->GetAttachment() == ATTACHMENT_NONE)
					action->mState = LIFT_PUT_AWAY_TOOL;
			}
			*movement = 0.0f;
		}
	} else if (state == 12 || state == 13) {
		// These states accept an A or B press. Their associated animation is still being identified.
		if (CanReadLiftInput(game) && game._5D080 == NULL && (pad->mTrigger & (PAD_BUTTON_A | PAD_BUTTON_B))) {
			action->mState = 14;
			action->_2C = 0.0f;
		}
		*movement = 0.0f;
	} else if (state == 15) {
		if (CanReadLiftInput(game)) {
			if (pad->mStickX > 0.8f) {
				action->mState = 16;
				action->_2C = 0.0f;
			} else if (pad->mTrigger & PAD_BUTTON_B) {
				action->mState = 17;
				action->_2C = 0.0f;
			}
		}
		*movement = 0.0f;
	} else if (state == LIFT_MUG_BEGIN || state == LIFT_MUG_USE) {
		if (!(pad->mButton & PAD_BUTTON_A))
			action->mState = LIFT_MUG_FINISH;
		*movement = 0.0f;
	} else if (state != LIFT_IDLE && state != LIFT_BRUSH_BEGIN && state != LIFT_BRUSH_USE) {
		*movement = 0.0f;
	}
}
