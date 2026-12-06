#include "game/xobjspider.h"

namespace {
const u8 NO_SPIDER_MODEL_SLOT = 255;
}

/**
 * @note Address: 0x800EAF18
 * @note Size: 0xA10
 */
extern "C" void fn_800EAF18(CarryInfo* carry, u8 slot, u32 frames, s32)
{
	if (slot == NO_SPIDER_MODEL_SLOT || lbl_8037E5C0[slot] == NULL) {
		carry->mPhase = CarryInfo::IDLE;
		carry->mFlags.mFlags &= ~CarryInfo::DRAW_MODEL;
		return;
	}

	switch (carry->mPhase) {
	case CarryInfo::START:
		lbl_8037E5C0[slot]->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		++carry->mPhase;
		break;
	case CarryInfo::PLAY:
	case CarryInfo::FINISH: {
		const bool finishing = carry->mPhase == CarryInfo::FINISH;
		if (carry->mObject != NULL) {
			s32 path[] = { 0, 0, 0, 0, 1, 1, 0, 0 };
			CJObj joint;
			joint.Attach(FindJointByPath(carry->mObject->mJObj, path, ARRAY_SIZE(path)));
			carry->mPos.Set(GetJointPosition(joint.mJObj));
		}

		HSD_AObj* end          = GetAObj(lbl_8037E5C0[slot]->mJObj);
		const f32 endFrame     = end != NULL ? HSD_AObjGetEndFrame(end) : 0.0f;
		HSD_AObj* current      = GetAObj(lbl_8037E5C0[slot]->mJObj);
		const f32 currentFrame = current != NULL ? HSD_AObjGetCurrentFrame(current) : 0.0f;
		const f32 lastFrame    = endFrame - (f32)frames;
		if (lastFrame <= currentFrame) {
			lbl_8037E5C0[slot]->SetAnim(finishing ? 0 : 2, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			if (finishing) {
				carry->mPhase = CarryInfo::IDLE;
				carry->mFlags.mFlags &= ~(CarryInfo::DRAW_MODEL | CarryInfo::INTERRUPTED);
			} else {
				++carry->mPhase;
			}
		}
		break;
	}
	}
}
