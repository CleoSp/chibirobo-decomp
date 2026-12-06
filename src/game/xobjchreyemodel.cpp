#include "game/cjobjinlineattach.h"
#include "game/xobj.h"
#include "game/xobjchr.h"

// Keeps these model subtrees out of the first-person view.
/**
 * @note Address: 0x800A30EC
 * @note Size: 0x5FC
 */
extern "C" void fn_800A30EC(XObj* player, BOOL hidden)
{
	if (!(player->mStatus.mFlags & 1ULL))
		return;

	s32 viewPath0[] = { 0, 1, 0, 1, 2 };
	CJObj viewJoint0(FindJointByPath(player->mJObj, viewPath0, ARRAY_SIZE(viewPath0)));
	s32 viewPath1[] = { 0, 1, 0, 1, 0 };
	CJObj viewJoint1(FindJointByPath(player->mJObj, viewPath1, ARRAY_SIZE(viewPath1)));
	s32 viewPath2[] = { 0, 1, 0, 0, 0 };
	CJObj viewJoint2(FindJointByPath(player->mJObj, viewPath2, ARRAY_SIZE(viewPath2)));

	if (hidden) {
		HSD_JObjSetFlagsAll(viewJoint0.mJObj, HIDDEN);
		HSD_JObjSetFlagsAll(viewJoint1.mJObj, HIDDEN);
		HSD_JObjSetFlagsAll(viewJoint2.mJObj, HIDDEN);
	} else {
		HSD_JObjClearFlagsAll(viewJoint0.mJObj, HIDDEN);
		HSD_JObjClearFlagsAll(viewJoint1.mJObj, HIDDEN);
		HSD_JObjClearFlagsAll(viewJoint2.mJObj, HIDDEN);
	}
}
