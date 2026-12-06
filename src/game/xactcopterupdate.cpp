#include "game/xchr.h"
#include "game/globals.h"
#include "game/gmath.h"
#include "game/video.h"
#include "game/cvec.h"
#include <sysdolphin/aobj.h>

extern "C" {
CVec fn_800C35F0(const XObjChr* chr);
void fn_800D7A78(XObjCopter* object); // landing
void fn_800D7AC8(XObjCopter* object); // descent
void fn_800D7B68(XObjCopter* object); // put away and stop the Copter sound
void fn_800D7BF0(XObjCopter* object); // show and unfold
}

enum CopterPlayerAnimation {
	ANIM_STAND      = 0x11,
	ANIM_DESCEND_1A = 0x1A,
	ANIM_LAND_1B    = 0x1B,
	ANIM_DESCEND    = 0x28,
	ANIM_DESCEND_38 = 0x38,
	ANIM_READY      = 0x4A,
	ANIM_LAND_59    = 0x59,
	ANIM_OPEN       = 0x814,
	ANIM_LAND       = 0x816,
	ANIM_CLOSE      = 0x817,
};

static inline f32 FloorClearance(const XObjChr* player)
{
	return player->_146D8 ? player->mMoveTranslate.y - player->_790 : 0.0f;
}

static inline void ReturnToStanding(XActCopter* act, f32 blend)
{
	XObjChr* player = act->mOwner;
	player->SetAnim(ANIM_STAND, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, blend, 10.0f);
	player->_A2C = 3;
	act->mState  = XActCopter::IDLE;
}

// Update the Chibi-Copter's timer, animation and landing state.
/**
 * @note Address: 0x800C2EB8
 * @note Size: 0x738
 */
extern "C" void fn_800C2EB8(XActCopter* act, s32 animId, const HSD_AObj* animation, u32 frames, f32, f32)
{
	if (act->mState == XActCopter::IDLE) {
		act->mFlightFrames = FRAME_RATE * ((s32)GetCopterParameter(0) / 100.0f);
	} else if (act->mState == XActCopter::GLIDE) {
		const f32 remaining = act->mFlightFrames - frames;
		act->mFlightFrames  = remaining;
		if (remaining < 0.0f) {
			act->mFlightFrames = 0.0f;
			act->mState        = XActCopter::DESCEND;
		}
	}

	const u32 animationFinished = AOBJ_NO_ANIM | AOBJ_REWINDED;
	switch (act->mState) {
	case XActCopter::OPEN:
		if (animId != ANIM_OPEN) {
			act->mOwner->SetAnim(ANIM_OPEN, TRUE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			fn_800D7BF0(&act->mOwner->mCopterObj);
		} else if (animation->flags & animationFinished) {
			act->mOwner->SetAnim(ANIM_READY, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			act->mState = XActCopter::IDLE;
		}
		break;
	case XActCopter::CLOSE:
		if (animId != ANIM_CLOSE) {
			act->mOwner->SetAnim(ANIM_CLOSE, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			fn_800D7B68(&act->mOwner->mCopterObj);
		} else if (animation->flags & animationFinished) {
			ReturnToStanding(act, 1.0f);
		}
		break;
	case XActCopter::GLIDE:
		fn_800C2DB0(act, frames, 5.0f * DEG2RAD);
		break;
	case XActCopter::DESCEND:
		fn_800C2DB0(act, frames, -1.0f);
		if (animId != ANIM_DESCEND) {
			act->mOwner->SetAnim(ANIM_DESCEND, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			fn_800D7AC8(&act->mOwner->mCopterObj);
		}
		if (FloorClearance(act->mOwner) <= 0.1f) {
			act->mOwner->SetAnim(ANIM_LAND, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
			fn_800D7A78(&act->mOwner->mCopterObj);
			act->mState = XActCopter::LAND;
		}
		break;
	case XActCopter::DESCEND_WITH_MOTION: {
		fn_800C2DB0(act, frames, -1.0f);
		if (animId != ANIM_DESCEND) {
			act->mOwner->SetAnim(ANIM_DESCEND, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			act->mOwner->mCopterObj.SetAnim(0, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		}
		XObjChr* player  = act->mOwner;
		const f32 height = FloorClearance(player);
		if (height <= 0.0f || (height <= 1.0f && fn_800C35F0(player).Length() > 0.5f)) {
			act->mOwner->SetAnim(ANIM_LAND, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
			fn_800D7A78(&act->mOwner->mCopterObj);
			act->mState = XActCopter::LAND;
		}
		break;
	}
	case XActCopter::LAND:
		fn_800C2DB0(act, frames, -1.0f);
		if (animation->flags & animationFinished)
			ReturnToStanding(act, 1.0f);
		break;
	case XActCopter::DESCEND_ANIM_38:
		if (animId != ANIM_DESCEND_38) {
			act->mOwner->SetAnim(ANIM_DESCEND_38, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			fn_800D7AC8(&act->mOwner->mCopterObj);
		}
		if (FloorClearance(act->mOwner) <= 0.1f) {
			act->mOwner->SetAnim(ANIM_LAND_59, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
			fn_800D7A78(&act->mOwner->mCopterObj);
			act->mState = XActCopter::LAND_ALT;
		}
		break;
	case XActCopter::DESCEND_ANIM_1A:
		if (animId != ANIM_DESCEND_1A) {
			act->mOwner->SetAnim(ANIM_DESCEND_1A, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			fn_800D7AC8(&act->mOwner->mCopterObj);
		}
		if (FloorClearance(act->mOwner) <= 0.1f) {
			act->mOwner->SetAnim(ANIM_LAND_1B, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
			fn_800D7A78(&act->mOwner->mCopterObj);
			act->mState = XActCopter::LAND_ALT;
		}
		break;
	case XActCopter::LAND_ALT:
		if (animation->flags & animationFinished)
			ReturnToStanding(act, 0.0f);
		break;
	}
}
