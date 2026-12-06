#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/cgs.h"
#include "game/evt.h"
#include <dolphin/os.h>

extern "C" s32 lbl_80660268;

namespace {
const s32 MODEL_MOUNT_COMMAND   = 100;
const s32 FIRST_NAMED_OBJECT_ID = 10000;
} // namespace

/**
 * @note Address: 0x800F2454
 * @note Size: 0x550 (US)
 */
extern "C" s32 fn_800F2454(XObjSpider* spider, s32 count, s32* args)
{
	if (args[0] != MODEL_MOUNT_COMMAND) {
		if (count > 0) {
			spider->mCommand = args[0];
			for (s32 i = 0; i < ARRAY_SIZE(spider->mArgs); ++i) {
				spider->mArgs[i] = i + 1 < count ? args[i + 1] : 0;
			}
		}
		return 0;
	}

	if (args[1] == 0) {
		spider->mFlags.mFlags &= ~XObjSpider::UPDATE_MODEL_MOUNTS;
		for (s32 i = 0; i < ARRAY_SIZE(spider->mModelMounts); ++i) {
			SpiderModelMount& mount = spider->mModelMounts[i];
			if (mount.mObject != NULL) {
				HSD_JObjClearMtxFlags(mount.mObject->mJObj);
				mount.mObject = NULL;
				mount.mJoint  = NULL;
			}
		}
		return 0;
	}

	u32 slot = 0;
	while (slot < ARRAY_SIZE(spider->mModelMounts) && spider->mModelMounts[slot].mObject != NULL) {
		++slot;
	}
	if (slot == ARRAY_SIZE(spider->mModelMounts)) {
		return 0;
	}

#if !defined(VERSION_PAL)
	OSReport("id = %d, argv[1]=%d\n", slot, args[1]);
#endif
	spider->mFlags.mFlags |= XObjSpider::UPDATE_MODEL_MOUNTS;
	SpiderModelMount& mount = spider->mModelMounts[slot];
	CGame& game             = lbl_8025C400;
	const s16 objectId      = (s16)args[1];
	if (args[1] < FIRST_NAMED_OBJECT_ID) {
		mount.mObject = game.mObjects[objectId];
	} else {
		mount.mObject = game._5D080 != NULL ? fn_8007F570(&game._5D080, objectId) : NULL;
	}
#if !defined(VERSION_PAL)
	if (mount.mObject == NULL) {
		OSReport("NULL===============\n");
	}
#endif

	// Command 100 uses a joint path after the object ID and path length.
	mount.mJoint = FindJointByPath(spider->mJObj, args + 3, args[2]);
	mount.UpdateTransform();
	return 0;
}

/**
 * @note Address: 0x800F29A4
 * @note Size: 0x498
 */
extern "C" void fn_800F29A4(XObjSpider* spider)
{
	if (!spider->mFlags.Check(XObjSpider::DRAW_DESCENT_LINE)) {
		return;
	}

	const u32 color = 0xFFFFFF00 | (u32)(90.0f * spider->mDescentLineOpacity);
	CJObj joint;
	joint.Attach(FindJointByPath(spider->mJObj, &lbl_80660268, 1));
	const Vec pos = GetJointPosition(joint.mJObj);

	CGs* gs = (CGs*)lbl_8025C400.mGs;
	HSD_StateInvalidate(HSD_STATE_ALL);
	if (gs->mCurRenderMode != NULL) {
		gs->mCurRenderMode->Invalidate();
	}
	if (gs->mCurTevStage != NULL) {
		gs->mCurTevStage->Invalidate();
	}
	if (gs->mCurChannel != NULL && !gs->mCurChannel->mDirty) {
		gs->mCurChannel->mDirty = TRUE;
	}
	if (gs->mCurRenderMode != NULL) {
		fn_8019B278(gs->mCurRenderMode, TRUE);
	}
	if (gs->mCurTevStage != NULL) {
		fn_8019AED0(gs->mCurTevStage, TRUE);
	}
	if (gs->mCurChannel != NULL) {
		fn_8019AE94(gs->mCurChannel, TRUE);
	}

	fn_8019AFA0(gs->mCurTevStage, 4);
	fn_8019B34C(gs->mCurRenderMode, 18, 5);
	fn_801992BC(gs, NULL, pos.x, pos.y, pos.z, color, pos.x, 300.0f, pos.z, color);
	fn_8019B34C(gs->mCurRenderMode, 12, 5);
}

// The original vtable has empty vfCC and vfC8 callbacks.
extern "C" void fn_800F2E3C(XObjSpider*)
{
}
extern "C" void fn_800F2E40(XObjSpider*)
{
}
