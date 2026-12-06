#include "game/xobjleticker.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/hsd_cobj.h"

extern "C" {
#include <sysdolphin/controller.h>
}

/**
 * @note Address: 0x800E260C
 * @note Size: 0x3AC
 */
extern "C" u8 fn_800E260C(XObjLeticker* leticker, f32 heading)
{
	XObj* linked        = lbl_8025C400.GetObject(leticker->mLinked[0]);
	const f32 crankYaw  = HSD_JObjGetRotationY(leticker->mJObj);
	const f32 linkedYaw = HSD_JObjGetRotationY(linked->mJObj);
	if ((f32)cos(linkedYaw - (heading + crankYaw)) < (f32)cos(DEG2RAD * 5.0f)) {
		leticker->mTravel     = 0.0f;
		leticker->mTurnFrames = 0;
		if (linked->mAnimId == 0) {
			linked->SetRotateY(heading + HSD_JObjGetRotationY(leticker->mJObj), 0.1f);
			leticker->mHeading = heading;
		}
	}

	HSD_AObj* animation = GetAObj(linked->mJObj);
	const f32 frame     = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
	animation           = GetAObj(linked->mJObj);
	const f32 end       = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
	if (frame < end) {
		return TRUE;
	}

	// Successive levels use successive child joints on the same branch.
	s32 path[9]     = { 0 };
	HSD_JObj* joint = GetJointByPath(linked->mJObj, path, leticker->mCurrentLevel + 1);
	if (joint != NULL) {
		Vec origin = { 0.0f, 0.0f, 0.0f };
		PSMTXMultVec(HSD_JObjGetMtxPtr(joint), &origin, &leticker->mCameraTarget);
	}
	return TRUE;
}

/**
 * @note Address: 0x800E29B8
 * @note Size: 0x4F4
 */
extern "C" u8 fn_800E29B8(XObjLeticker* leticker, f32 heading)
{
	CGame& game = lbl_8025C400;
	CPad pad(0);
	XObj* platform     = game.GetObject(leticker->mLinked[0]);
	XObj* stack        = game.GetObject(leticker->mLinked[1]);
	leticker->mHeading = heading;
	platform->SetRotateY(heading + HSD_JObjGetRotationY(leticker->mJObj), 0.1f);
	stack->SetRotateY(heading + HSD_JObjGetRotationY(leticker->mJObj), 0.1f);
	if (pad.mPad->mButton & HSD_PAD_STICK_DOWN) {
		return TRUE;
	}

	CVec probe(stack->mMoveTranslate);
	// Test above the stack at the height the crank would raise it to.
	probe.y = leticker->GetStackHeight() + HSD_JObjGetTranslationY(leticker->mJObj);
	probe.y += 9.0f;
	probe.y += 3.0f;
	probe.y += 6.0f;

	for (s32 i = 0; i < game.mObjectCount; ++i) {
		XObj* object    = game.GetObject(i);
		const u64 flags = object->mStatus.mFlags;
		if (!(flags & 1ULL) || !(flags & 0x10000ULL)) {
			continue;
		}
		const u32 id = object->mId;
		if (id == leticker->mId || id == platform->mId || id == stack->mId) {
			continue;
		}
		const UnkObjData* data = object->mAttr._00;
		if (data == NULL || data->mArchiveLink == NULL) {
			continue;
		}

		const f32 x = object->mMoveTranslate.x - probe.x;
		const f32 z = object->mMoveTranslate.z - probe.z;
		if (sqrtf(x * x + z * z) > 100.0f + (5.0f + object->_6F8)) {
			continue;
		}

		CVec push;
		CVec hit;
		const u32 contact = object->vfFC(&probe, &probe, 5.5f, 6.0f, &push, &hit, NULL, 0);
		if (contact & 2) {
			return FALSE;
		}
		if (contact & 1) {
			const f32 floorHeight = object->_6FC[object->_274];
			if (__fpclassifyf(floorHeight) == FP_NAN || probe.y <= floorHeight) {
				return FALSE;
			}
		}
	}
	return TRUE;
}
