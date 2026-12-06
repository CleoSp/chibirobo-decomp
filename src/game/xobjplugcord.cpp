#include "game/xobjattachment.h"

/**
 * @note Address: 0x800DBA7C
 * @note Size: 0x150
 */
extern "C" void fn_800DBA7C(XObjPlugCord* cord, s32 count, f32 x, f32 y, f32 z, f32 segmentLength)
{
	cord->mCount = count;
	static XObjPlugCordPoint points[128];
	cord->mPoints = points;
	fn_800DB810(cord, x, y, z);
	cord->mSegmentLength      = segmentLength;
	cord->mEndSource[0]       = NULL;
	cord->mEndSource[1]       = NULL;
	cord->mEndSource[2]       = NULL;
	cord->_3C                 = 0.0f;
	cord->_40                 = 0.0f;
	cord->mEndHeightSource[0] = NULL;
	cord->mEndHeightSource[1] = NULL;
	cord->_54                 = 6;
	cord->mWidth              = 0.2f;
	cord->mColor = cord->_60 = 255;
	cord->mAlpha             = 0;
	cord->mFlags             = 0;
	cord->mFlags |= 1;
	cord->mFlags &= ~8;
}
