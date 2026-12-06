#include "game/xobjsound.h"
#include "game/cgame.h"

static const u64 OBJECT_ACTIVE  = 0x1;
static const u64 OBJECT_VISIBLE = 0x10000;

/**
 * @note Address: 0x800DD38C
 * @note Size: 0xB0
 */
void XObjSound::UpdateSfx(f32 frame)
{
	if ((mStatus.mFlags & OBJECT_ACTIVE) && (mStatus.mFlags & OBJECT_VISIBLE)) {
		CSound* sound = reinterpret_cast<CSound*>(&lbl_8025C400.mSound);
		mSfx.Update(mAnimId, frame, fn_8001DF00(sound, &mMoveTranslate, 0));
	}
}
