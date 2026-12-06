#ifndef _GAME_XOBJCHRSUIT_H
#define _GAME_XOBJCHRSUIT_H

#include "game/xchr.h"
#include "game/stagedata.h"

extern "C" {
extern s32 lbl_802262F4[];
extern const char* lbl_802262D0[];
}

static inline BOOL LoadSuitAssets(XObjChr* chr)
{
	if (chr->mSuit == 0)
		return TRUE;
	if (chr->mSuitLoad == 0)
		return TRUE;
	switch (chr->mSuitLoad) {
	case 1: {
		XObj* item = &chr->mSuitObj[chr->mSuit];
		s32 id     = chr->mSuit == 7 ? lbl_802262F4[chr->mSuitSpecial] : chr->mSuit + 25;
		if (!item->vf9C(CoordInfo(GetSpawnData(id))))
			break;
		HSD_JObj** joint = &chr->mSuitJoint[chr->mSuit];
		if (*joint == NULL) {
			s32 path[4] = { 0, 1, 0, 0 };
			*joint      = GetJointByPath(item->mJObj, path, 4);
		}
		chr->mSuitLoad++;
	}
	case 2: {
		const char* path = lbl_802262D0[chr->mSuit];
		BOOL ready       = path != NULL ? LoadJointAnimationAsync(&chr->mSuitAnim, path) : TRUE;
		if (ready) {
			chr->mSuitLoad = 0;
			return TRUE;
		}
		break;
	}
	}
	return FALSE;
}

#endif
