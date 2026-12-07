#include "game/xact.h"

extern "C" void PSMTXTrans(Mtx matrix, f32 x, f32 y, f32 z);
extern "C" void PSMTXRotRad(Mtx matrix, char axis, f32 angle);

/**
 * @note Address: 0x800D5190
 * @note Size: 0x39C
 */
// Finds the point used to aim a jump or a rope movement at the target floor.
extern "C" Vec GetTargetFloorPosition(const XAction* action)
{
	Vec anchor         = { 0.0f, 0.0f, 0.0f };
	const XObj* target = action->mTarget;
	if (target == NULL)
		return anchor;

	const XObjFloor& floor = target->mFloors[action->mTargetFloor];
	const Vec center       = { floor._04[0] / 100.0f, floor._04[1] / 100.0f, floor._04[2] / 100.0f };
	const Vec size         = { floor._14[0] / 100.0f, floor._14[1] / 100.0f, floor._14[2] / 100.0f };
	const CVec floorOffset = target->mMoveScale * center;
	const CVec floorScale  = target->mMoveScale * size;
	const Vec& position    = target->mMoveTranslate;
	const f32 floorYaw     = DEG2RAD * floor._10;
	const f32 yaw          = target->mMoveRotate.y + floorYaw;

	Mtx translation, rotation, offset, scale, transform;
	PSMTXTrans(translation, position.x, position.y, position.z);
	PSMTXTrans(offset, floorOffset.x, floorOffset.y, floorOffset.z);
	PSMTXScale(scale, floorScale.x, floorScale.y, floorScale.z);
	PSMTXRotRad(rotation, 'y', yaw);
	PSMTXConcat(translation, rotation, transform);
	PSMTXConcat(transform, offset, transform);
	PSMTXConcat(transform, scale, transform);
	PSMTXMultVec(transform, &anchor, &anchor);
	return anchor;
}
