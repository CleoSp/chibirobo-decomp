#include "game/cgame.h"
#include "game/cmotioncontrolcamera.h"

/**
 * @note Address: stage07 .text 0x0
 * @note Size: 0x78
 */
extern "C" s32 CmdAddObjFlagList(s32, s32 count, s32* objectIds)
{
	for (s32 i = 0; i < count; ++i) {
		CCameraActionScroll2* camera = static_cast<CCameraActionScroll2*>(lbl_8025C400.mCameraTable[CAMACTION_SCROLL2]);
		camera->AddHideObj(objectIds[i]);
	}
	return 0;
}
