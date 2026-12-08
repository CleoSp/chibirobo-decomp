#include "game/wii/cgame.h"
#include "game/wii/xobjchr.h"

static XObj* gameBotan2;

extern "C" s32 Stage16_Init(s32 arg)
{
	gameBotan2 = NULL;
	return 1;
}

// NONMATCHING: the object and placement temporaries differ.
extern "C" s32 Stage16_Update(s32 arg)
{
	if (gameBotan2 != NULL) {
		XObj* other    = gGame.GetPlayer();
		CVec* otherPos = other->GetPos();
		CVec* pos      = gameBotan2->GetPos();
		f32 angle      = atan2(otherPos->x - pos->x, otherPos->z - pos->z);
		gameBotan2->SetRotateY(angle, 0.0f);
	} else {
		XObj* obj;
		s32 i;
		for (i = 0; i < gGame.mXObjs.mObjectCount && gameBotan2 == NULL; i++) {
			obj = gGame.mXObjs.mObjects[i];
			if ((obj->mStatus.mFlags & 1) && obj->GetKind() == 0x2E9) {
				gameBotan2 = obj;
			}
		}
	}
	return 1;
}

extern "C" s32 Stage16_CmdNop(s32 cmd, s32 count, s32* args)
{
	return 0;
}
