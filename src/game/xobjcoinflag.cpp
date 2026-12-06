#include "game/stagedata.h"
#include "game/xobjflags.h"

/**
 * @note Address: 0x800E20F8
 * @note Size: 0x44
 */
s32 XObjCoin::GetFlagIndex()
{
	s32 placementId = mPlacementParam1;
	if (placementId > 0) {
		s32 base = GetStageCollectionFlagBase(STAGE_COLLECTION_COINS);
		return base + placementId;
	}
	return 0;
}
