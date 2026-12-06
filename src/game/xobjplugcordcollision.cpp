#include "game/xobjattachment.h"
#include "game/cgame.h"
#include "game/cvec.h"
#include "game/xobjmap.h"

extern "C" void PSMTXTrans(Mtx matrix, f32 x, f32 y, f32 z);
extern "C" void PSMTXRotRad(Mtx matrix, char axis, f32 angle);

/**
 * @note Address: 0x800D9B10
 * @note Size: 0x44C (US)
 */
// Find the floor below the loose plug, including platforms that can support it.
extern "C" f32 fn_800D9B10(XObjPlugCord* cord, Vec* position, f32 radius, f32 height)
{
	CGame& game  = lbl_8025C400;
	XObjMap* map = reinterpret_cast<XObjMap*>(game.mPools[0].mObjects);
	XObjMapHit mapHit;
	if (!fn_800B2ABC(map, position, &mapHit, NULL)) {
		mapHit.mTriangle = -1;
		mapHit.mTrigon   = -1;
		mapHit.mHeight   = position->y;
	}
	cord->mFloorTriangle = mapHit.mTriangle;
	cord->mFloorTrigon   = mapHit.mTrigon;
	cord->mFloorHeight   = mapHit.mHeight;

	f32 highest = cord->mFloorHeight;
	for (s32 i = 0; i < game.mObjectCount; ++i) {
		XObj* object    = game.mObjects[i];
		const u64 flags = object->mStatus.mFlags;
		if (!(flags & 1) || !(flags & 0x10000) || (flags & 0x100000))
			continue;
		const f32 dx = object->mMoveTranslate.x - position->x;
		const f32 dz = object->mMoveTranslate.z - position->z;
		if (sqrtf(dx * dx + dz * dz) > 100.0f + (radius + object->_6F8))
			continue;

		s32 floorIndex = 0;
		while (floorIndex != -1) {
			const CVec from(*position);
			const CVec to(*position);
			CVec push, contact;
			if (object->vfFC(&from, &to, radius, height, &push, &contact, &floorIndex, 0) & 1) {
				const f32 surfaceY = object->_6FC[object->_274];
				if (surfaceY <= 1.0f + position->y && surfaceY >= highest)
					highest = surfaceY;
			}
		}
	}
	if (highest > cord->mFloorHeight)
		cord->mFloorHeight = highest;
	return cord->mFloorHeight;
}

/**
 * @note Address: 0x800D9F5C
 * @note Size: 0x574 (US)
 */
// Move the point out to the circumference of each overlapping floor shape.
extern "C" BOOL fn_800D9F5C(Vec* position, XObj* object, f32 extraRadius)
{
	const u64 flags = object->mStatus.mFlags;
	if (!(flags & 0x0200000000000000ULL) || (flags & 0x4C00000000000000ULL))
		return FALSE;

	CVec flatPoint(position->x, 0.0f, position->z);
	BOOL moved = FALSE;
	for (const XObjFloor* floor = object->mFloors; floor->mId != -1; ++floor) {
		if (floor->mId != 0 && floor->mId != 1)
			continue;
		const Vec center   = { floor->_04[0] / 100.0f, floor->_04[1] / 100.0f, floor->_04[2] / 100.0f };
		const Vec size     = { floor->_14[0] / 100.0f, floor->_14[1] / 100.0f, floor->_14[2] / 100.0f };
		const CVec offset  = object->mMoveScale * center;
		const CVec scale   = object->mMoveScale * size;
		const f32 floorYaw = DEG2RAD * floor->_10;
		const f32 yaw      = object->mMoveRotate.y + floorYaw;

		Mtx translation, localOffset, rotation, shapeScale, transform;
		PSMTXTrans(translation, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
		PSMTXTrans(localOffset, offset.x, offset.y, offset.z);
		PSMTXScale(shapeScale, scale.x, scale.y, scale.z);
		PSMTXRotRad(rotation, 'y', yaw);
		PSMTXConcat(translation, rotation, transform);
		PSMTXConcat(transform, localOffset, transform);
		PSMTXConcat(transform, shapeScale, transform);

		CVec flatCenter(0.0f, 0.0f, 0.0f);
		PSMTXMultVec(transform, &flatCenter, &flatCenter);
		const f32 centerY = flatCenter.y;
		flatCenter.y      = 0.0f;
		const f32 radius  = extraRadius + scale.x;
		if (!(PSVECDistance(&flatCenter, &flatPoint) < radius))
			continue;

		CVec outward = flatPoint - flatCenter;
		outward.Normalize();
		const CVec edge = flatCenter + outward * radius;
		if (position->y <= 1.0f + (centerY + scale.y) && position->y >= (centerY - scale.y) - 1.0f) {
			position->x = edge.x;
			position->z = edge.z;
			moved       = TRUE;
		}
	}
	return moved;
}
