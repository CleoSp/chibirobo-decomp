#include "game/xobjspidersmall.h"
#include "game/gmath.h"

/**
 * @note Address: 0x800F5690
 * @note Size: 0x130
 */
extern "C" BOOL fn_800F5690(XObjSpiderSmall* spider)
{
	f32 x    = spider->mTargetPos.x - spider->mMoveTranslate.x;
	f32 y    = spider->mTargetPos.y - spider->mMoveTranslate.y;
	f32 z    = spider->mTargetPos.z - spider->mMoveTranslate.z;
	f32 dist = sqrtf(x * x + y * y + z * z);
	return dist <= spider->mTargetRadius + spider->mRadius;
}
