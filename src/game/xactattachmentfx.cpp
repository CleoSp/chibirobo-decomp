#include "game/xchr.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/gmath.h"

extern "C" {
extern const s32 lbl_8066021C;
extern const s32 lbl_80660220[2];
void fn_8009F4F8(CJObj* object, s32 depth, s32* path, f32 x, f32 y, f32 z);
}

// Reset a Popper shot when changing attachments or resetting the player.
/**
 * @note Address: 0x800C2D18
 * @note Size: 0x98
 */
extern "C" void fn_800C2D18(XActPopperShot* shot)
{
	shot->mActive    = FALSE;
	shot->mHitTarget = NULL;
	fn_80024E0C(&shot->mPtcl);
	shot->mRing[0].mAmount = 0.0f;
	shot->mRing[1].mAmount = 0.0f;
	if (shot->mGen != NULL) {
		reinterpret_cast<CParticle*>(lbl_8025C400.mParticle)->Kill(shot->mGen);
		shot->mGen = NULL;
	}
	if (shot->mChargeGen != NULL) {
		reinterpret_cast<CParticle*>(lbl_8025C400.mParticle)->Kill(shot->mChargeGen);
		shot->mChargeGen = NULL;
	}
}

// Bob Chibi's model during flight, then settle it to its original height.
/**
 * @note Address: 0x800C2DB0
 * @note Size: 0x108
 */
extern "C" void fn_800C2DB0(XActCopter* act, u32 frames, f32 bobRate)
{
	if (bobRate > 0.0f) {
		act->mBobPhase  = (f32)fmod(bobRate * frames + act->mBobPhase, TWO_PI);
		act->mBobHeight = 0.4f * (f32)sin(act->mBobPhase) + 0.4f;
		s32 jointPath   = lbl_8066021C;
		fn_8009F4F8(act->mOwner, 1, &jointPath, 0.0f, act->mBobHeight, 0.0f);
	} else {
		if (act->mBobHeight > 0.0f) {
			const f32 height = act->mBobHeight - 0.2f * frames;
			act->mBobHeight  = height;
			if (height <= 0.0f)
				act->mBobHeight = 0.0f;
		}
		s32 jointPath = lbl_80660220[0];
		fn_8009F4F8(act->mOwner, 1, &jointPath, 0.0f, act->mBobHeight, 0.0f);
	}
}
