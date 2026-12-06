#include "game/xobjflags.h"

/**
 * @note Address: 0x800E13C4
 * @note Size: 0x7C
 */
extern "C" s32 fn_800E13C4(XObjCoin* coin, s32 count, const u32* args)
{
	if (count < 1)
		return 0;
	coin->mLaunchRequest = args[0];
	if (count < 2)
		coin->mLaunchAngle = 0;
	else
		coin->mLaunchAngle = args[1];
	// The command also provides the launch speed and seven remaining arguments.
	coin->mLaunchSpeed = args[2];
	coin->mParams[0]   = args[3];
	coin->mParams[1]   = args[4];
	coin->mParams[2]   = args[5];
	coin->mParams[3]   = args[6];
	coin->mParams[4]   = args[7];
	coin->mParams[5]   = args[8];
	coin->mParams[6]   = args[9];
	return 0;
}
