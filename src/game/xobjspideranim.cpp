#include "game/xobjspider.h"

/**
 * @note Address: PAL 0x800EC9B4
 * @note Size: 0x3C
 */
void XObjSpider::SetAnim(s32 id, BOOL force, void* jointAnim, void* matAnim, void* shapeAnim, f32 frame, f32 rate, f32 blend, f32 blendRate)
{
	XObj::SetAnim(id, force, jointAnim, matAnim, shapeAnim, frame, rate, blend, blendRate);
	mAnimStartFrame = frame;
}
