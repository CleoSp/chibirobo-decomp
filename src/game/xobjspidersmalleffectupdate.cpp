#include "game/xobjspidersmall.h"
#include "game/cgame.h"
#include "game/hsd_cobj.h"

namespace {
const u8 NO_EFFECT_SLOT = 255;
const u64 MENU_PAUSED   = 0x400;
} // namespace

/**
 * @note Address: 0x800F4F48
 * @note Size: 0x4B0
 */
extern "C" void fn_800F4F48(XObjSpiderSmallFx* effect, u8 slot, u32 frames, s32 unused)
{
	if (lbl_8025C400.mStatus.mFlags & MENU_PAUSED)
		return;

	XObj* model = slot != NO_EFFECT_SLOT ? lbl_8037E7D0.mFx[slot] : NULL;
	if (model == NULL) {
		effect->mState = XObjSpiderSmallFx::IDLE;
		effect->mStatus.mFlags &= ~XObjSpiderSmallFx::VISIBLE;
		return;
	}
	if (!effect->mStatus.Check(XObjSpiderSmallFx::VISIBLE))
		return;

	switch (effect->mState) {
	case XObjSpiderSmallFx::PLAY_TRANSFER:
	case XObjSpiderSmallFx::PLAY_DEFEAT:
		model->SetAnim(effect->mState == XObjSpiderSmallFx::PLAY_TRANSFER ? 1 : 2, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		++effect->mState;
		break;

	case XObjSpiderSmallFx::WAIT_FOR_TRANSFER:
	case XObjSpiderSmallFx::WAIT_FOR_DEFEAT: {
		HSD_AObj* animation = GetAObj(model->mJObj);
		const f32 end       = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
		animation           = GetAObj(model->mJObj);
		const f32 current   = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
		if (!(end - (f32)frames <= current))
			break;
		// Fall through and restore the pooled model's default animation.
	}
	case XObjSpiderSmallFx::STOP:
		model->SetAnim(0, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		effect->mState = XObjSpiderSmallFx::IDLE;
		effect->mStatus.mFlags &= ~XObjSpiderSmallFx::VISIBLE;
		break;
	}
}
