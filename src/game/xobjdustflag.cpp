#include "game/stagedata.h"
#include "game/xobjflags.h"

/**
 * @note Address: 0x800DFB24
 * @note Size: 0x44
 */
s32 XObjDust::GetFlagIndex()
{
	s32 placementId = mPlacementParam1;
	if (placementId > 0) {
		s32 base = GetStageCollectionFlagBase(STAGE_COLLECTION_DUST);
		return base + placementId;
	}
	return 0;
}
