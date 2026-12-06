#include "game/xchr.h"
#include <dolphin/pad.h>

extern "C" {
BOOL fn_8009FEDC(XObjChr* player);
void fn_800D7AC8(XObjCopter* object);
}

/**
 * @note Address: 0x800C361C
 * @note Size: 0xC8
 */
extern "C" void fn_800C361C(XActCopter* act, const CPadOne* pad, f32* weight)
{
	if (act->mState == XActCopter::GLIDE) {
		if ((pad->mTrigger & PAD_BUTTON_B) || fn_8009FEDC(act->mOwner)) {
			act->mState = XActCopter::DESCEND;
			fn_800D7AC8(&act->mOwner->mCopterObj);
		}
		*weight = 1.0f;
	} else if (act->mState == XActCopter::DESCEND || act->mState == XActCopter::DESCEND_ANIM_38
	           || act->mState == XActCopter::DESCEND_ANIM_1A) {
		if (!(pad->mTrigger & PAD_BUTTON_B))
			fn_8009FEDC(act->mOwner);
		*weight = 1.0f;
	} else if (act->mState != XActCopter::IDLE) {
		*weight = 0.0f;
	}
}
