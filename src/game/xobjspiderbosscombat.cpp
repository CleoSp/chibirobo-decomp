#include "game/xobjspiderboss.h"
#include "game/cgame.h"
#include "game/cscrn.h"
#include "game/globals.h"
#include "game/gmath.h"
#include "game/infoscrn.h"
#include "game/video.h"
#include "game/xchr.h"
#include "game/xobjspidersmall.h"

extern "C" {
#include <sysdolphin/controller.h>

CVec fn_800621E0(XObj* object);
u8 fn_800A0000(XObjChr* player);
void fn_800A0014(XObjChr* player, BOOL start, BOOL cancel, f32 value);
f32 fn_800A0414(XObjChr* player);
u8 fn_800D4B60(XActLift* action);
void fn_8010BF80();
void fn_8010EF70();
void fn_8010FDA0(s32 index);
}

namespace {
const u32 PENDING_HIT         = 2;
const u32 HIT_REACTION_ACTIVE = 0x10;
const u32 CONTACT_DISABLED    = 0x80000;
const u32 ALTERNATE_ENCOUNTER = 0x40000000;
const u32 PLAYER_GRABBED      = 0x80000000;

const u64 GAME_RUNNING     = 1;
const u64 GAME_STOPPED     = 0x22;
const u32 STICK_DIRECTIONS = HSD_PAD_STICK_UP | HSD_PAD_STICK_DOWN | HSD_PAD_STICK_LEFT | HSD_PAD_STICK_RIGHT;

const s32 BATTERY_DRAIN_INTERVAL = 30;
const f32 BATTERY_DRAIN_AMOUNT   = 4.0f;
const f32 SMALL_PLAYER_RADIUS    = 2.0f;
} // namespace

/**
 * @note Address: 0x80103F54
 * @note Size: 0x7E8 (US)
 */
extern "C" void fn_80103F54(XObjSpiderBoss* spider, u32 /* frames */)
{
	CGame& game     = lbl_8025C400;
	XObjChr* player = game.mPlayer;
	CPad pad(0);
	if (spider->mSpiderStatus.Check(XObjSpiderBoss::HOLD_PLAYER) && player->_980.Check(PLAYER_GRABBED)) {
		HSD_JObj* joint  = FindJointByPath(spider->mJObj, lbl_8020AFC0.mHeldPlayerJoint, ARRAY_SIZE(lbl_8020AFC0.mHeldPlayerJoint));
		Vec pos          = GetJointPosition(joint);
		const f32 radius = fn_800A0414(game.mPlayer);
		const f32 offset = radius + 0.5f;
		pos.y -= 6.0f;
		f32 heading
		    = PI + (f32)atan2(spider->mMoveTranslate.x - player->mMoveTranslate.x, spider->mMoveTranslate.z - player->mMoveTranslate.z);
		pos.x += offset * (f32)sin(heading);
		pos.z += offset * (f32)cos(heading);
		player->SetPos(pos, 0);

		const bool acceptsInput = (game.mStatus.mFlags & GAME_RUNNING) && !(game.mStatus.mFlags & GAME_STOPPED)
		                       && ((game.mDvdStatus == 0 && game.mPrevDvdStatus == 0) || game.mDiskOk);
		if (acceptsInput && (pad.mPad->mButton & STICK_DIRECTIONS)) {
			player->SetAnim(4, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			heading = game._E5DEC[1] - (f32)atan2(pad.mPad->mStickX, pad.mPad->mStickY);
		} else {
			const s32 anim = radius < SMALL_PLAYER_RADIUS ? 230 : 1;
			player->SetAnim(anim, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		}
		player->SetRotateY(heading, 0.0f);
	}

	if (spider->mSpiderStatus.Check(XObjSpiderBoss::UPDATE_MODEL_MOUNTS)) {
		for (s32 i = 0; i < ARRAY_SIZE(spider->mModelMounts); ++i) {
			SpiderModelMount& mount = spider->mModelMounts[i];
			if (mount.mJoint == NULL || mount.mObject == NULL)
				continue;

			Mtx jointMatrix;
			PSMTXCopy(HSD_JObjGetMtxPtr(mount.mJoint), jointMatrix);
			Vec jointScale;
			HSD_MtxGetScale(jointMatrix, &jointScale);
			const CVec objectScale = fn_800621E0(mount.mObject);
			Mtx scale, offset, transform;
			PSMTXScale(scale, objectScale.x / jointScale.x, objectScale.y / jointScale.y, objectScale.z / jointScale.z);
			PSMTXConcat(jointMatrix, scale, transform);
			const CObjVec& pos = mount.mObject->mMoveTranslate;
			PSMTXTrans(offset, pos.x, pos.y, pos.z);
			PSMTXConcat(transform, offset, transform);
			HSD_JObjCopyMtx(mount.mObject->mJObj, transform);
		}
	}
}

/**
 * @note Address: 0x8010473C
 * @note Size: 0xA64 (US)
 */
extern "C" void fn_8010473C(XObjSpiderBoss* spider, u32 frames)
{
	CGame& game     = lbl_8025C400;
	CStatus& status = spider->mSpiderStatus;
	if (spider->mBlinkState == 1) {
		spider->vf12C(1, spider->mBlinkTimer % 30 < 15 ? 128 : 0, 0, 0, 0.0f);
		if (++spider->mBlinkTimer > 20) {
			status.mFlags &= ~HIT_REACTION_ACTIVE;
			spider->vf12C(1, 0, 0, 0, 0.0f);
			spider->mBlinkTimer = 0;
			spider->mBlinkState = 0;
		}
	} else if (spider->mBlinkState == 0 && status.Check(PENDING_HIT) && !status.Check(HIT_REACTION_ACTIVE)) {
		fn_8001E660((CSound*)&game.mSound, 0x12A);
		status.mFlags &= ~PENDING_HIT;
		const f32 chargeThreshold = (s32)GetPlayerActionParameter(31) / 100.0f;
		spider->mHitPoints -= spider->mHitStrength >= chargeThreshold ? 3 : 1;
		if (spider->mHitPoints < 0)
			spider->mHitPoints = 0;

		if (game.mPlayer->mParams.mBattery <= 30.0f && status.Check(ALTERNATE_ENCOUNTER))
			spider->mHitPoints = 0;

		if (!status.Check(ALTERNATE_ENCOUNTER)) {
			if (spider->mHitPoints < 22)
				fn_8010FDA0(0);
			if (spider->mHitPoints < 19)
				fn_8010FDA0(1);
			if (spider->mHitPoints < 16) {
				fn_8010FDA0(2);
				fn_8010FDA0(8);
			}
			if (spider->mHitPoints < 13)
				fn_8010FDA0(3);
			if (spider->mHitPoints < 11) {
				fn_8010FDA0(4);
				fn_8010FDA0(9);
			}
			if (spider->mHitPoints < 9)
				fn_8010FDA0(5);
			if (spider->mHitPoints < 6) {
				fn_8010FDA0(6);
				fn_8010FDA0(10);
			}
			if (spider->mHitPoints < 3)
				fn_8010FDA0(7);
			if (spider->mHitPoints <= 0)
				fn_8010EF70();
		}

		if (spider->mHitPoints > 0) {
			spider->mBlinkState = 1;
			spider->mBlinkTimer = 0;
			status.mFlags |= HIT_REACTION_ACTIVE;
		} else {
			fn_8010BF80();
			fn_8001E660((CSound*)&game.mSound, 0x16001F);
			spider->mSpeed = 0.0f;
			if (status.Check(ALTERNATE_ENCOUNTER)) {
				spider->SetState(2);
				status.mFlags |= HIT_REACTION_ACTIVE;
			} else {
				spider->SetState(1);
			}
		}
	}

	Vec pull = { 0.0f, 0.0f, 0.0f };
	if (status.Check(XObjSpiderBoss::PULL_PLAYER)) {
		const Vec& pos     = game.mPlayer->mMoveTranslate;
		const f32 dx       = pos.x - spider->mMoveTranslate.x;
		const f32 dy       = pos.y - spider->mMoveTranslate.y;
		const f32 dz       = pos.z - spider->mMoveTranslate.z;
		const f32 distance = sqrtf(dy * dy + dx * dx + dz * dz);
		f32 strength       = 0.4f * (220.0f - distance);
		if (strength > 4.0f)
			strength = 4.0f;
		const f32 heading = PI + (f32)atan2(dx, dz);
		pull.x            = strength * (f32)sin(heading);
		pull.z            = strength * (f32)cos(heading);
		if (fn_800D4B60(&game.mPlayer->mLift)) {
			pull.x = 0.0f;
			pull.z = 0.0f;
		}
	}
	game.mPlayer->_158C4.Set(pull);

	XObjChr* player     = game.mPlayer;
	const Vec playerPos = player->mMoveTranslate;
	const f32 dx        = playerPos.x - spider->mMoveTranslate.x;
	const f32 dy        = playerPos.y - spider->mMoveTranslate.y;
	const f32 dz        = playerPos.z - spider->mMoveTranslate.z;
	const f32 distance  = sqrtf(dy * dy + dx * dx + dz * dz);
	if (distance < 28.0f && !fn_800A0000(game.mPlayer) && status.Check(XObjSpiderBoss::CONTACT_ATTACK) && !status.Check(CONTACT_DISABLED))
		player->vf138(playerPos, 4.0f);

#if defined(VERSION_PAL)
	const s32 flashDuration = lbl_80660D4C;
#else
	const s32 flashDuration = 60;
#endif
	SmallSpiderDrainFlash& flash = lbl_8065B2CC;
	if (fn_800A0414(game.mPlayer) < SMALL_PLAYER_RADIUS && status.Check(XObjSpiderBoss::HOLD_PLAYER) && --spider->mBatteryDrainTimer <= 0) {
		Params& params    = game.mPlayer->mParams;
		const f32 battery = params.mBattery - BATTERY_DRAIN_AMOUNT;
		params.mBattery   = battery > 0.0f ? battery : 0.0f;
		if (params.mBattery > params.mMaxBattery)
			params.mBattery = params.mMaxBattery;
		spider->mBatteryDrainTimer = BATTERY_DRAIN_INTERVAL;

		if (lbl_8065B2D4 == 0) {
			status.mFlags |= XObjSpiderBoss::OWNS_DRAIN_FLASH;
			lbl_8065B2D4 = 1;
		}
		if (status.Check(XObjSpiderBoss::OWNS_DRAIN_FLASH)) {
			flash.mFramesLeft = flashDuration;
			flash.mUpdates    = 0;
		}
	}
	if (status.Check(XObjSpiderBoss::OWNS_DRAIN_FLASH)) {
		fn_800A0014(player, FALSE, TRUE, 0.0f);
		if (flash.mFramesLeft > 0) {
			flash.mFramesLeft -= frames;
			if (flash.mFramesLeft < 0)
				flash.mFramesLeft = 0;
			++flash.mUpdates;

			CScrnColor* color = (CScrnColor*)game.mHitFlashColor;
			if (flash.mFramesLeft > 0) {
				const s32 red = 128.0f * ((f32)flash.mFramesLeft / flashDuration);
				player->vf12C(1, red, 0, 0, 0.0f);
				fn_80023EE0(color, red, 0, 0, 0, red, 0, 0, 0, 0.0f);
			} else {
				player->vf12C(1, 0, 0, 0, 0.0f);
				fn_80023EE0(color, 0, 0, 0, 0, 100, 100, 200, 0, 0.0f);
			}
		}
	}

	InfoScrn* info = (InfoScrn*)game.mInfoScrn;
	if (fn_800665E0(info) && status.Check(XObjSpiderBoss::HOLD_PLAYER)) {
		fn_80066190(info, 0, 1);
		spider->ReleasePlayer(game.mPlayer);
	}
}
