#include "game/xobjattachment.h"
#include "game/cjobjinlineattach.h"
#include "game/gmath.h"
#include <string.h>

extern "C" {
extern const s32 lbl_80660228;
extern const s32 lbl_8066022C;
extern const s32 lbl_8020A7B0[8];
}

static inline HSD_JObj* RadarPitchJoint(HSD_JObj* root)
{
	s32 path[4];
	memcpy(path, &lbl_8020A7B0[4], sizeof(path));
	return FindJointByPath(root, path, ARRAY_SIZE(path));
}

/**
 * @note Address: 0x800D6418
 * @note Size: 0x6A8
 */
extern "C" void fn_800D6418(XObjRadar* object)
{
	object->Show();
	object->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
	object->mState = 1;

	s32 yawPath = lbl_8066022C;
	CJObj joint(FindJointByPath(object->mJObj, &yawPath, 1));
	joint.SetRotationY(object->mYaw, 0);
	joint.Attach(RadarPitchJoint(object->mJObj));
	joint.SetRotationX(object->mPitch, 0);
}

// XObjRadar::vf9C
/**
 * @note Address: 0x800D6AC0
 * @note Size: 0x4D8
 */
extern "C" BOOL fn_800D6AC0(XObjRadar* object, const CoordInfo& info)
{
	BOOL loaded = fn_80091C80(object, &info);
	if (loaded) {
		CJObj joint;
		if (__fpclassifyf(object->mYaw) == FP_NAN) {
			s32 yawPath = lbl_80660228;
			joint.Attach(FindJointByPath(object->mJObj, &yawPath, 1));
			object->mYaw = joint.mRotate.y;
		}
		if (__fpclassifyf(object->mPitch) == FP_NAN) {
			joint.Attach(RadarPitchJoint(object->mJObj));
			object->mPitch = joint.mRotate.x;
		}
	}
	return loaded;
}
