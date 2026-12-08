#include "game/wii/cgame.h"
#include "rel/wii/trash.h"

extern "C" void SetFafaPartVisibility(s32 mode);

extern "C" s32 Stage07_Init(s32 arg)
{
	InitTrash();
	return 1;
}

// NONMATCHING: the object table cursor and the current object swap registers.
extern "C" s32 Stage07_Update(s32 arg)
{
	XObj* actor;
	s32 i;
	if (IsWiiSfxPlaying(&gGame.mSound, 0x3CB)) {
		for (i = 0; i < gGame.mXObjs.mObjectCount; i++) {
			actor = gGame.mXObjs.mObjects[i];
			if ((actor->mStatus.mFlags & 1) && (actor->mStatus.mFlags & 0x10000) && actor->mCoord.mPlacement->mObjectId == 0xD0) {
				PSVECDistance(&gGame.mMotionControlCamera.mCamera.mView.mInterest, actor->GetPos());
				SetWiiSfxVolume(&gGame.mSound, 0x3CB, GetSoundVolumeAtPosition(&gGame.mSound, actor->GetPos(), 1), 0.0f);
			}
		}
	}
	UpdateTrash(arg);
	return 1;
}

extern "C" s32 Stage07_Draw(s32 arg)
{
	DrawTrashStack();
	return 1;
}

extern "C" s32 Stage07_Exit(s32 arg)
{
	ExitTrash();
	return 1;
}

extern "C" s32 Stage07_CmdNop(s32 cmd, s32 count, s32* args)
{
	return 0;
}

extern "C" s32 CmdSetFafaPartVisibility(s32 cmd, s32 count, s32* args)
{
	SetFafaPartVisibility(args[0]);
	return 0;
}

// NONMATCHING: the pool, stride and counter registers differ.
extern "C" s32 CmdSetObj37PartVisibility(s32 cmd, s32 count, s32* args)
{
	for (s32 i = 0; i < 400; i++) {
		XObj* entry = gGame.mXObjs.mPools[10].Get(i);
		if (entry->GetKind() == 0x37) {
			break;
		}
	}
	return 0;
}

extern "C" s32 CmdAddObjFlagList(s32 cmd, s32 count, s32* values)
{
	for (s32 i = 0; i < count; i++) {
		static_cast<CCameraActionScroll2*>(gGame.mCameraActions.mTable[CAMACTION_SCROLL2])->AddHideObj(values[i]);
	}
	return 0;
}
