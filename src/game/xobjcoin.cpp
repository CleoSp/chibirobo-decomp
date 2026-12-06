#include "game/xobjflags.h"
#include "game/hsd_cobj.h"
#include <math.h>
#include <stdlib.h>
#include "game/gmath.h"
#include "game/stagedata.h"

/**
 * @note Address: 0x800E1E60
 * @note Size: 0xD0
 */
extern "C" BOOL fn_800E1E60(XObjCoin* coin, CoordInfo* info)
{
	coin->mPlacementParam1 = info->_00->_2C;
	if (coin->IsFlagSet())
		return TRUE;
	if (fn_80091C80(coin, info)) {
		coin->mStatus.mFlags |= 0x10000000ULL;
		return TRUE;
	}
	return FALSE;
}

/**
 * @note Address: 0x800E1F30
 * @note Size: 0x1C8
 */
extern "C" void fn_800E1F30(XObjCoin* coin)
{
	fn_800928E8(coin);
	s32 sign       = rand() & 1 ? 1 : -1;
	coin->mSpin    = (DEG2RAD * (rand() % 360)) * sign;
	HSD_AObj* aobj = GetAObj(coin->mJObj);
	f32 end        = aobj != NULL ? HSD_AObjGetEndFrame(aobj) : 0.0f;
	if (end > 0.0f) {
		f32 frame              = fmod((f32)rand(), end);
		UnkStageObj* placement = coin->mCoord._00;
		coin->SetAnim(placement->_30, TRUE, NULL, NULL, NULL, frame, 1.0f, 1.0f, 10.0f);
	}
	coin->mCollectScale  = 0.0f;
	coin->mState         = 0;
	coin->mLaunchRequest = 0;
	coin->mBouncing      = 0;
}
