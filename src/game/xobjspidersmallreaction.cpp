#include "game/xobjspidersmall.h"
#include "game/cgame.h"
#include "game/cscrn.h"
#include "game/hsd_cobj.h"
#include "game/infoscrn.h"
#include "game/stagedata.h"
#include "game/video.h"
#include "game/xchr.h"

#include <stdlib.h>

extern "C" {
void fn_800EA554(Vec* pos, Vec* target, s32 animation);
void fn_800F53F8(u8 visible);
void fn_800F54B4(XObjSpiderSmall* spider);
f32 fn_800A0414(XObjChr* player);
void fn_800A0014(XObjChr* player, BOOL start, BOOL cancel, f32 value);
}

namespace {
const u64 OBJECT_VISIBLE         = 0x10000;
const u64 SCRIPTED_OBJECT_FLAG   = 0x4000000000000ULL;
const u64 SUPPRESS_QUAKE         = 0x100;
const u32 PENDING_HIT            = 2;
const u32 HIT_REACTION_ACTIVE    = 0x10;
const u32 GRABBING_PLAYER        = 0x800000;
const u32 OWNS_DRAIN_FLASH       = 0x1000000;
const u32 DEFEATED               = 0x80000;
const u8 NO_EFFECT_SLOT          = 255;
const s32 BATTERY_DRAIN_INTERVAL = 30;

inline s32 ChooseCoinAnimation(s32 stage, s32 index)
{
	if (stage == FindStageIndexByName("stage07")) {
		switch (index) {
		case 0:
		case 3:
		case 5:
		case 7:
		case 10:
			return 1;
		case 2:
		case 8:
			return 0;
		default:
			return 2;
		}
	}
	return rand() % 2 > 0 ? 2 : (rand() % 4 > 1 ? 1 : 0);
}
} // namespace

/**
 * @note Address: 0x800FC970
 * @note Size: 0x590
 */
extern "C" void fn_800FC970(XObjSpiderSmall* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	++spider->mTimer;
	spider->vf12C(1, 0, spider->mTimer % 30 < 15 ? 128 : 0, 0, 0.0f);

	switch (spider->mStep) {
	case 0:
		if (spider->mSpiderStatus.Check(GRABBING_PLAYER))
			fn_800F54B4(spider);
		fn_8001E904((CSound*)&game.mSound, 0x127, 255);
		if (!(game.mStatus.mFlags & SUPPRESS_QUAKE))
			fn_800242A8((CScrnQuake*)game.mQuake, 0.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f);

		lbl_8037E7D0.mStatus[game.mStage][spider->_AB4].mFlags |= DEFEATED;
		spider->mFx.mStatus.mFlags |= XObjSpiderSmallFx::VISIBLE;
		spider->mFx.mPos.Set(spider->mMoveTranslate);
		spider->mFx.mState = XObjSpiderSmallFx::PLAY_DEFEAT;
		++spider->mStep;
		break;

	case 1: {
		++spider->mStep;
		spider->mTimer = 0;
		spider->mStatus.mFlags &= ~OBJECT_VISIBLE;
		spider->mSpiderStatus.mFlags |= DEFEATED;
		spider->mSpiderStatus.mFlags &= ~0x100000U;

		Vec pos             = spider->mMoveTranslate;
		const s32 animation = ChooseCoinAnimation(game.mStage, spider->_258);
		fn_800EA554(&pos, &spider->mHome, spider->_AA8 != 0 ? 2 : animation);
		break;
	}
	case 2: {
		spider->mStatus.mFlags &= ~OBJECT_VISIBLE;
		const u8 slot = spider->mFxIndex;
		XObj* effect  = slot != NO_EFFECT_SLOT ? lbl_8037E7D0.mFx[slot] : NULL;
		if (effect != NULL) {
			HSD_AObj* animation = GetAObj(effect->mJObj);
			const f32 end       = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
			animation           = GetAObj(effect->mJObj);
			const f32 current   = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
			if (!(end - (f32)frames <= current))
				break;
		}
		if (slot != NO_EFFECT_SLOT) {
			lbl_8037E940[slot] = -1;
			spider->mFxModel   = NULL;
			spider->mFxIndex   = NO_EFFECT_SLOT;
		}
		++spider->mStep;
		break;
	}
	}
}

/**
 * @note Address: 0x800FCF00
 * @note Size: 0x4
 */
extern "C" void fn_800FCF00(XObjSpiderSmall* spider, u32 frames)
{
}

/**
 * @note Address: 0x800FCF04
 * @note Size: 0x6DC
 */
extern "C" void fn_800FCF04(XObjSpiderSmall* spider, u32 unused)
{
	CGame& game     = lbl_8025C400;
	CStatus& status = spider->mSpiderStatus;
	const s32* args = spider->mEvtArgs + 1;
	switch (spider->mEvtArgs[0]) {
	case 1:
		if (!status.Check(0x8000))
			spider->SetState(XObjSpiderSmall::STATE_DEFEAT);
		break;

	case 2:
		game._5D08C = status.Check(0x10000);
		break;

	case 3:
		game._5D08C = status.Check(0x80000);
		break;

	case 4:
		status.mFlags |= 0x200000;
		break;

	case 5:
		status.mFlags |= 0x400000;
		break;

	case 6:
		spider->mStatus.mFlags |= SCRIPTED_OBJECT_FLAG;
		break;

	case 7:
		if (args[0] == 1)
			status.mFlags &= ~0x2000000U;
		else
			status.mFlags |= 0x2000000U;
		spider->mEvtArgs[1] = 0;
		break;

	case 8:
		fn_800FFB00(spider);
		fn_800FF168(spider);
		break;

	case 9:
		spider->mHome.x    = args[0] / 100.0f;
		spider->mHome.y    = args[1] / 100.0f;
		spider->mHome.z    = args[2] / 100.0f;
		spider->mTargetPos = spider->mHome;
		spider->mMoveTranslate.Set(spider->mHome);
		spider->mMoveTranslate.SetTarget(spider->mMoveTranslate);
		break;

	case 10:
		spider->mAreaPos.x = args[0] / 100.0f;
		spider->mAreaPos.y = args[1] / 100.0f;
		spider->mAreaPos.z = args[2] / 100.0f;
		spider->mAreaWidth = args[3];
		spider->mAreaDepth = args[4];
		break;

	case 11:
		spider->mSpeed = 0.0f;
		spider->SetState(5);
		spider->mFx.mStatus.mFlags |= XObjSpiderSmallFx::VISIBLE;
		spider->mFx.mState = XObjSpiderSmallFx::STOP;
		break;

	case 12:
		status.mFlags |= 0x40000;
		spider->mStatus.mFlags |= OBJECT_VISIBLE | 0x4000000000000ULL;
		spider->SetState(6);
		status.mFlags |= 0x8000;
		spider->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 0.0f, 0.0f, 10.0f);
		spider->mTransferScale = 0.0f;
		spider->mTargetScale   = 0.0f;
		spider->mSpeed         = 0.0f;
		spider->ClaimFreeEffectSlot();
		break;

	case 21:
		if (!status.Check(0x8000 | 0x80000) && (spider->mStatus.mFlags & OBJECT_VISIBLE))
			spider->SetState(9);
		break;

	case 23:
		fn_800F53F8(args[0] == 1);
		spider->mEvtArgs[1] = 0;
		break;

	default:
		return;
	}
	spider->mEvtArgs[0] = 0;
}

/**
 * @note Address: 0x800FD5E0
 * @note Size: 0x40C
 */
extern "C" void fn_800FD5E0(XObjSpiderSmall* spider, u32 frames)
{
	CGame& game     = lbl_8025C400;
	CStatus& status = spider->mSpiderStatus;
	if (status.Check(PENDING_HIT) && !status.Check(HIT_REACTION_ACTIVE)) {
		fn_8001E660((CSound*)&game.mSound, 0x12A);
		status.mFlags &= ~PENDING_HIT;
		spider->SetState(XObjSpiderSmall::STATE_DEFEAT);
		spider->mHitPoints -= spider->mHitStrength >= 10.0f ? 5 : 1;
		if (spider->mHitPoints < 0)
			spider->mHitPoints = 0;
	}

#if defined(VERSION_PAL)
	const s32 flashDuration = lbl_80660D4C;
#else
	const s32 flashDuration = 60;
#endif
	XObjChr* player              = game.mPlayer;
	SmallSpiderDrainFlash& flash = lbl_8065B2CC;
	if (status.Check(GRABBING_PLAYER) && game._5D080 == NULL && fn_800A0414(player) < 2.0f && --spider->_A94 <= 0) {
		Params& params    = game.mPlayer->mParams;
		const f32 battery = params.mBattery - 3.0f;
		params.mBattery   = battery > 0.0f ? battery : 0.0f;
		if (params.mBattery > params.mMaxBattery)
			params.mBattery = params.mMaxBattery;
		spider->_A94 = BATTERY_DRAIN_INTERVAL;

		if (lbl_8065B2D4 == 0) {
			status.mFlags |= OWNS_DRAIN_FLASH;
			lbl_8065B2D4 = 1;
			fn_80066190((InfoScrn*)game.mInfoScrn, 1, 1);
		}
		if (status.Check(OWNS_DRAIN_FLASH)) {
			flash.mFramesLeft = flashDuration;
			flash.mUpdates    = 0;
		}
	}
	if (status.Check(OWNS_DRAIN_FLASH)) {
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
	fn_800FCF04(spider, frames);
}
