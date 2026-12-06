#include "game/xobjspiderboss.h"
#include "game/cgame.h"
#include "game/evt.h"
#include "game/infoscrn.h"
#include "game/xchr.h"

#include <dolphin/os.h>

extern "C" {
void fn_800660E8(InfoScrn* info, u8 show, s32 mode);
void fn_8010FE68(s32 index);
void fn_8010F208();
void fn_8010C0F0(s32 anim);
void fn_8010D390(s32 mode);
}

void XObjSpiderBoss::ReleasePlayer(XObjChr* player)
{
	mSpiderStatus.mFlags &= ~HOLD_PLAYER;
	player->_980.mFlags = 0x20000007;
	player->mPadReset   = TRUE;
}

namespace {
const s32 MODEL_MOUNT_COMMAND   = 100;
const s32 FIRST_NAMED_OBJECT_ID = 10000;

bool HandleMountCommand(XObjSpiderBoss* spider, CGame& game, s32* args)
{
	if (args[1] == 0) {
		spider->mSpiderStatus.mFlags &= ~XObjSpiderBoss::UPDATE_MODEL_MOUNTS;
		for (s32 i = 0; i < ARRAY_SIZE(spider->mModelMounts); ++i) {
			SpiderModelMount& mount = spider->mModelMounts[i];
			if (mount.mObject != NULL) {
				HSD_JObjClearMtxFlags(mount.mObject->mJObj);
				mount.mObject = NULL;
				mount.mJoint  = NULL;
			}
		}
		return true;
	}

	for (s32 i = 0; i < ARRAY_SIZE(spider->mModelMounts); ++i) {
		SpiderModelMount& mount = spider->mModelMounts[i];
		if (mount.mObject != NULL)
			continue;
#if !defined(VERSION_PAL)
		OSReport("id = %d, argv[1]=%d\n", i, args[1]);
#endif
		spider->mSpiderStatus.mFlags |= XObjSpiderBoss::UPDATE_MODEL_MOUNTS;
		const s16 objectId = (s16)args[1];
		if (args[1] < FIRST_NAMED_OBJECT_ID)
			mount.mObject = game.mObjects[objectId];
		else
			mount.mObject = game._5D080 != NULL ? fn_8007F570(&game._5D080, objectId) : NULL;
#if !defined(VERSION_PAL)
		if (mount.mObject == NULL)
			OSReport("NULL===============\n");
#endif
		// The object and joint path are supplied by the encounter script.
		mount.mJoint = FindJointByPath(spider->mJObj, args + 3, args[2]);
		mount.UpdateTransform();
		return true;
	}

	// With all eight mounts in use, retail runs any pending ordinary command.
	return false;
}
} // namespace

/**
 * @note Address: 0x8010535C
 * @note Size: 0x980 (US)
 */
extern "C" s32 fn_8010535C(XObjSpiderBoss* spider, s32 count, s32* args)
{
	CGame& game = lbl_8025C400;
	if (args[0] == MODEL_MOUNT_COMMAND) {
		if (HandleMountCommand(spider, game, args))
			return 0;
	} else {
		if (count < 1)
			return 0;
		for (s32 i = 0; i < ARRAY_SIZE(spider->mEvtArgs); ++i)
			spider->mEvtArgs[i] = i < count ? args[i] : 0;
	}

	s32* command = spider->mEvtArgs;
	switch (command[0]) {
	case 1:
		spider->SetState(2);
		spider->mSpiderStatus.mFlags &= ~XObjSpiderBoss::FROZEN;
		break;
	case 2:
		game._5D08C = spider->mSpiderStatus.Check(0x10000);
		break;
	case 3:
		lbl_80367A2C[command[1]] = spider->mSpiderStatus.Check(0x80000);
		break;
	case 4:
		spider->mSpiderStatus.mFlags |= 0x200000;
		break;
	case 5:
		spider->mSpiderStatus.mFlags |= 0x400000;
		break;
	case 6:
		spider->mStatus.mFlags |= 0x100000ULL;
		break;
	case 7:
		if (command[1] == 1)
			spider->mSpiderStatus.mFlags &= ~XObjSpiderBoss::FROZEN;
		else
			spider->mSpiderStatus.mFlags |= XObjSpiderBoss::FROZEN;
		command[1] = 0;
		break;
	case 8:
	case 12:
		break;
	case 9:
		spider->mBasePos.x = command[1] / 100.0f;
		spider->mBasePos.y = command[2] / 100.0f;
		spider->mBasePos.z = command[3] / 100.0f;
		spider->mTargetPos = spider->mBasePos;
		spider->mMoveTranslate.Set(spider->mBasePos);
		spider->mMoveTranslate.SetTarget(spider->mMoveTranslate);
		break;
	case 10:
		spider->mAreaPos.x = command[1] / 100.0f;
		spider->mAreaPos.y = command[2] / 100.0f;
		spider->mAreaPos.z = command[3] / 100.0f;
		spider->mAreaWidth = command[4];
		spider->mAreaDepth = command[5];
		break;
	case 11:
		spider->mSpeed = 0.0f;
		break;
	case 16:
		for (s32 i = 0; i < 11; ++i)
			fn_8010FE68(i);
		fn_8010F208();
		break;
	case 17:
		if (command[1] == 1) {
			spider->mSpiderStatus.mFlags |= XObjSpiderBoss::HOLD_PLAYER;
			game.mPlayer->_980.mFlags = 0x40000000;
			game.mPlayer->mPadReset   = FALSE;
			game.mPlayer->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		} else {
			spider->ReleasePlayer(game.mPlayer);
		}
		break;
	case 18:
		fn_800660E8((InfoScrn*)game.mInfoScrn, command[1] == 1, 1);
		break;
	case 20:
		fn_8010C0F0(4);
		break;
	case 22:
		fn_8010D390(2);
		break;
	default:
		return 0;
	}
	command[0] = 0;
	return 0;
}
