#include "game/xobj.h"

extern "C" void PSMTXTrans(Mtx matrix, f32 x, f32 y, f32 z);
extern "C" void PSMTXRotRad(Mtx matrix, char axis, f32 angle);

/**
 * @note Address: 0x8008C274
 * @note Size: 0x558
 */
// Finds the lower contact point used to align a held object with the player's carry joint.
extern "C" CVec fn_8008C274(XObj* object, s32 floorIndex, const Vec* offset)
{
	if (!(object->mStatus.mFlags & 0x0200000000000000ULL))
		return object->mMoveTranslate;

	const XObjFloor& floor = object->mFloors[floorIndex];
	const Vec zero         = { 0.0f, 0.0f, 0.0f };
	const CVec position    = object->mMoveTranslate + (offset != NULL ? *offset : zero);
	const Vec center       = { floor._04[0] / 100.0f, floor._04[1] / 100.0f, floor._04[2] / 100.0f };
	const Vec size         = { floor._14[0] / 100.0f, floor._14[1] / 100.0f, floor._14[2] / 100.0f };
	const CVec floorOffset = object->mMoveScale * (object->_794 + center);
	const CVec floorScale  = object->mMoveScale * size;
	const f32 floorYaw     = DEG2RAD * floor._10;
	const f32 yaw          = object->mMoveRotate.y + floorYaw;

	f32 localY;
	switch (floor.mId) {
	case 0:
	case 1:
		localY = -1.0f;
		break;
	case 2:
		localY = -(2.0f / sqrtf(3.0f)) * 0.5f;
		break;
	default:
		return object->mMoveTranslate;
	}

	Mtx translation, rotation, shapeOffset, scale, transform;
	PSMTXTrans(translation, position.x, position.y, position.z);
	PSMTXTrans(shapeOffset, floorOffset.x, floorOffset.y, floorOffset.z);
	PSMTXScale(scale, floorScale.x, floorScale.y, floorScale.z);
	PSMTXRotRad(rotation, 'y', yaw);
	PSMTXConcat(translation, rotation, transform);
	PSMTXConcat(transform, shapeOffset, transform);
	PSMTXConcat(transform, scale, transform);

	Vec contact = { 0.0f, localY, 0.0f };
	PSMTXMultVec(transform, &contact, &contact);
	return CVec(contact);
}
