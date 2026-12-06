#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/cscrn.h"
#include <stdlib.h>

extern "C" {
void fn_8010CDDC(f32 x, f32 y, f32 z);
void fn_800EA554(Vec* position, Vec* target, s32 animation);
}

namespace {
const u64 VISIBLE              = 0x10000;
const u64 SUPPRESS_QUAKE       = 0x100;
const u32 DEFEAT_COMPLETE      = 0x80000;
const u32 BLOCK_NEARBY_SPIDORS = 0x100000;
const u8 NO_MODEL_SLOT         = 255;
} // namespace

/**
 * @note Address: 0x800EF958
 * @note Size: 0x454
 */
extern "C" void fn_800EF958(XObjSpider* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	++spider->mCounter;
	spider->vf12C(1, 0, spider->mCounter % 30 < 15 ? 128 : 0, 0, 0.0f);

	switch (spider->mPhase) {
	case 0:
		fn_8001E660((CSound*)&game.mSound, 0x132);
		spider->SetAnim(25, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		if (spider->mSlot != NO_MODEL_SLOT) {
			if (spider->mSlotCarry.mObject != NULL) {
				spider->mSlotCarry.mObject->mStatus.mFlags &= ~VISIBLE;
			}
			lbl_8037E600[spider->mSlot] = -1;
			spider->mSlotCarry.mObject  = NULL;
			spider->mSlot               = NO_MODEL_SLOT;
		}
		spider->mDefeatTicks = 44;
		++spider->mPhase;
		break;
	case 1:
		spider->mDefeatTicks -= frames;
		if (spider->mDefeatTicks < 0) {
			const Vec& pos = spider->mMoveTranslate;
			fn_8010CDDC(pos.x, pos.y, pos.z);
			if (!(game.mStatus.mFlags & SUPPRESS_QUAKE)) {
				fn_800242A8((CScrnQuake*)game.mQuake, 0.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f);
			}
			++spider->mPhase;
		}
		break;
	case 2: {
		HSD_AObj* animation = GetAObj(spider->mJObj);
		const f32 end       = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
		animation           = GetAObj(spider->mJObj);
		const f32 current   = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
		if (end - (f32)frames <= current) {
			++spider->mPhase;
			spider->mCounter = 0;
			spider->mStatus.mFlags &= ~VISIBLE;
			spider->mFlags.mFlags |= DEFEAT_COMPLETE;
			spider->mFlags.mFlags &= ~BLOCK_NEARBY_SPIDORS;
			Vec position     = spider->mMoveTranslate;
			const s32 bounce = rand() % 2 > 0 ? 2 : (rand() % 4 > 1 ? 1 : 0);
			Vec target       = { spider->mHome.x, 0.0f, spider->mHome.z };
			fn_800EA554(&position, &target, bounce);
		}
		break;
	}
	}
}
