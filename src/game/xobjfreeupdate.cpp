#include "game/xobjfree.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/xchr.h"
#include <math.h>
#include <stdlib.h>

extern "C" const Vec lbl_8020A960; // Break particle dimensions.

namespace {
const u64 BREAK_REQUESTED = 0x2000000000000000ULL;
const u64 BREAKING        = 0x4000000000000000ULL;
} // namespace

// XObjFree::vfA4
/**
 * @note Address: 0x800DDB8C
 * @note Size: 0x4AC (US)
 */
extern "C" void fn_800DDB8C(XObjFree* object, u32 frames)
{
	fn_80090ED4(object, frames);
	if (object->mStatus.mFlags & BREAK_REQUESTED) {
		object->mStatus.mFlags &= ~BREAK_REQUESTED;
		object->mStatus.mFlags |= BREAKING;
		object->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		object->vf12C(1, 200, 200, 200, 0.0f);
		object->vf12C(1, 0, 0, 0, 0.4f);

		for (s32 i = 0; i < 10; ++i) {
			const f32 angle     = DEG2RAD * (rand() % 360);
			const f32 sine      = sin(angle);
			const f32 velocityX = sine * (rand() % 100) / 150.0f;
			const f32 cosine    = cos(angle);
			const f32 velocityZ = cosine * (rand() % 100) / 150.0f;
			const f32 velocityY = (rand() % 100) / 200.0f;
			const Vec velocity  = { velocityX, velocityY, velocityZ };
			Vec position        = object->mMoveTranslate;
			position.x += velocity.x * (rand() % 100) / 100.0f;
			position.z += velocity.z * (rand() % 100) / 100.0f;
			fn_80024E50(&lbl_8025C400.mPlayer->mPtcl, &position, &lbl_8020A960, &velocity, 0xFFFFFFF0);
		}
		object->mFlash = 1.0f;
	}

	if (object->mStatus.mFlags & BREAKING) {
		const HSD_AObj* animation = GetAObj(object->mJObj);
		if (animation != NULL && (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)))
			object->ClearAnim();
		if (object->mFlash > 0.0f) {
			object->mFlash -= 0.04f;
			if (object->mFlash <= 0.0f)
				object->Release();
		}
	}
}
