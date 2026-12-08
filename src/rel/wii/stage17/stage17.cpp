#include "game/wii/cgame.h"

extern "C" s32 Stage17_Init(s32 arg)
{
	return 1;
}

extern "C" s32 Stage17_CmdSetCameraScroll(s32 cmd, s32 count, s32* values)
{
	for (s32 i = 0; i < count; i++) {
		f32 v = values[i] / 100.0f;
		if (v <= 0.0f) {
			continue;
		}
		switch (i) {
		case 0:
			static_cast<CCameraActionScroll*>(gGame.mCameraActions.mTable[CAMACTION_SCROLL])->mNearDistance = v;
			break;
		case 1:
			static_cast<CCameraActionScroll*>(gGame.mCameraActions.mTable[CAMACTION_SCROLL])->mFarDistance = v;
			break;
		case 2:
			static_cast<CCameraActionScroll*>(gGame.mCameraActions.mTable[CAMACTION_SCROLL])->mScrollFov = v;
			break;
		}
	}
	return 0;
}
