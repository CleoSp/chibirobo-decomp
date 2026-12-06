#include "game/xobjflags.h"

/**
 * @note Address: 0x800E213C
 * @note Size: 0xC0
 */
extern "C" BOOL fn_800E213C(XObjItem* item, CoordInfo* info)
{
	BOOL result = fn_80091C80(item, info);
	if (result && item->IsFlagSet())
		item->mStatus.mFlags &= ~0x10000ULL;
	return result;
}
