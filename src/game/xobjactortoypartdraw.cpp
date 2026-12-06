#include "game/xobjactor.h"
#include "game/hsd_jobj.h"

extern "C" void fn_80107620(XObjActor* actor);

// XObjActorToy::vfAC
extern "C" void fn_8012214C(XObjActorToy* toy)
{
	fn_80107620(toy);

	XObj* const parts[] = { &toy->mFirst, &toy->mSecond };
	for (s32 i = 0; i < ARRAY_SIZE(parts); ++i) {
		XObj& part = *parts[i];
		if (!(part.mStatus.mFlags & 0x10000ULL))
			continue;

		HSD_JObjGetTranslation(toy->mJObj, &part.mTranslate);
		HSD_JObjSetTranslate(part.mJObj, &part.mTranslate);
		HSD_JObjGetScale(toy->mJObj, &part.mScale);
		HSD_JObjSetScale(part.mJObj, &part.mScale);
		part.mRotate.y = HSD_JObjGetRotationY(toy->mJObj);
		if (part.mJObj->flags & USE_QUATERNION) {
			Quaternion rotation;
			EulerToQuat(&part.mRotate, &rotation);
			HSD_JObjSetRotation(part.mJObj, &rotation);
		} else {
			HSD_JObjSetRotationY(part.mJObj, part.mRotate.y);
		}
		if (toy->mJObj->flags & CLASSICAL_SCALE)
			HSD_JObjSetFlags(part.mJObj, CLASSICAL_SCALE);
		else
			HSD_JObjClearFlags(part.mJObj, CLASSICAL_SCALE);
		part.vfAC();
	}
}
