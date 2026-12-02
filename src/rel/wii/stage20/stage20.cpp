#include "game/wii/cgame.h"

static XObj* timeAnimObj;

// NONMATCHING: retail has the object table cursor in r5 and the current object in r4; this build swaps them.
extern "C" s32 Stage20_Init(s32 arg)
{
	XObj* obj;
	s32 i;
	timeAnimObj = NULL;
	for (i = 0; i < gGame.mXObjs.mObjectCount; i++) {
		obj = gGame.mXObjs.mObjects[i];
		if ((obj->mStatus.mFlags & 1) && obj->mCoord.mPlacement->mObjectId == 0x2CD) {
			timeAnimObj = obj;
		}
	}
	return 1;
}

// NONMATCHING: the float registers differ.
extern "C" s32 Stage20_Update(s32 arg)
{
	if (timeAnimObj != NULL) {
		f32 x = 150.0f * gGame.mTimeState.mTime;
		if (gGame.mTimeState.mMode == 1) {
			x += 150.0f;
		}
		timeAnimObj->SetAnim(0, TRUE, x, 1.0f, 0.0f, 15.0f);
	}
	return 1;
}

extern "C" s32 Stage20_NoOpSlot5(s32 arg)
{
	return 1;
}

extern "C" s32 Stage20_CmdNop(s32 cmd, s32 count, s32* args)
{
	return 0;
}
