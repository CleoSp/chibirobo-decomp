#include "game/xobjspider.h"

/**
 * @note Address: 0x800EBDBC
 * @note Size: 0x64
 */
extern "C" bool IsSpiderInsideMovementArea(XObjSpider* spider)
{
	f32 x     = spider->mMoveTranslate.x;
	f32 z     = spider->mMoveTranslate.z;
	f32 left  = spider->mAreaPos.x + spider->mRadius;
	f32 right = (spider->mAreaPos.x + spider->mAreaWidth) - spider->mRadius;
	f32 near  = spider->mAreaPos.z + spider->mRadius;
	f32 far   = (spider->mAreaPos.z + spider->mAreaDepth) - spider->mRadius;
	if (left > x || right < x || near > z || far < z)
		return false;
	return true;
}
