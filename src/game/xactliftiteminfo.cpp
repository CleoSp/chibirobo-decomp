#include "game/xchr.h"

/**
 * @note Address: 0x800D4330
 * @note Size: 0x10
 */
extern "C" s32 GetInventoryCountByIndex(Params* params, u32 index)
{
	return params->mInventory.mItems[index].mCount;
}

/**
 * @note Address: 0x800D4340
 * @note Size: 0x28
 */
extern "C" s32 GetObjectItemId(XObj* object)
{
	return object->GetObjFlags();
}
