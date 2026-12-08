#include "game/xobjflags.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/csound.h"
#include "game/globals.h"
#include "game/hsd_cobj.h"
#include "game/stagedata.h"
#include "game/xchr.h"
#include <math.h>

extern "C" {
extern const Vec lbl_8020A930; // battery pickup effect rotation
extern const Vec lbl_8020A93C; // fully shrunk pickup scale
void fn_800E11B8(XObjCoin* coin, u32 frames);
}

namespace {
const u64 PICKED_UP = 0x4000000000000000ULL;
const u64 IN_FLIGHT = 0x100000ULL;

enum PickupType {
	PICKUP_UNKNOWN,
	PICKUP_MONEY,
	PICKUP_SCRAP,
	PICKUP_BATTERY,
	PICKUP_HAPPY_POINTS,
};

inline PickupType GetPickupType(s32 id)
{
	if (id < 0 || id >= 400)
		return PICKUP_UNKNOWN;
	if (id < 100)
		return PICKUP_MONEY;
	if (id < 200)
		return PICKUP_SCRAP;
	if (id < 300)
		return PICKUP_BATTERY;
	return PICKUP_HAPPY_POINTS;
}
} // namespace

// XObjCoin::vf100
/**
 * @note Address: 0x800E1440
 * @note Size: 0x540 (US)
 */
extern "C" s32 fn_800E1440(XObjCoin* coin, s32, s32 contact)
{
	if ((contact & 3) == 1)
		return contact;
	if (coin->mStatus.mFlags & IN_FLIGHT)
		return 0;

	CGame& game     = lbl_8025C400;
	XObjChr* player = game.mPlayer;
	player->vf12C(1, 0, 120, 120, 0.0f);
	player->vf12C(1, 0, 0, 0, 0.2f);
	player->mFallDistance = 0.0f;
	coin->mStatus.mFlags |= PICKED_UP;
	coin->SetFlag();

	const s32 id = coin->GetObjFlags();
	s32 sound    = -1;
	switch (GetPickupType(id)) {
	case PICKUP_MONEY:
		AdjustPlayerMoney(&player->mParams, GetPickupRewardValue(id));
		sound = 0x89;
		break;
	case PICKUP_SCRAP: {
		s32 reward = GetPickupRewardValue(id - 97);
		if (reward == 0) {
			// A zero reward uses the pickup type associated with the current animation.
			CoordInfo spawn(GetSpawnData(coin->mAnimId + 39));
			AttrInfo attr(&spawn);
			reward = GetPickupRewardValue(GetObjDataFlags(attr._00) - 97);
		}
		AddPlayerScrap(&player->mParams, reward);
		sound = 0x123;
		break;
	}
	case PICKUP_BATTERY: {
		Params& params    = player->mParams;
		const s32 reward  = GetPickupRewardValue(id - 193);
		const f32 battery = params.mBattery + reward;
		params.mBattery   = battery > 0.0f ? battery : 0.0f;
		if (params.mBattery > params.mMaxBattery)
			params.mBattery = params.mMaxBattery;
		((CParticle*)game.mParticle)->CreateSRT(0x10014, 1, coin->mMoveTranslate, coin->mMoveScale, lbl_8020A930, FALSE);
		sound = 0x8E;
		break;
	}
	case PICKUP_HAPPY_POINTS:
		AdjustPlayerExperience(&player->mParams, GetPickupRewardValue(id - 292));
		sound = 0x11D;
		break;
	default:
		break;
	}
	if (sound >= 0)
		fn_8001E904(reinterpret_cast<CSound*>(&game.mSound), sound, 255);
	coin->mCollectScale = 1.0f;
	return 0;
}

// XObjCoin::vfA4
/**
 * @note Address: 0x800E1980
 * @note Size: 0x4E0 (US)
 */
extern "C" void fn_800E1980(XObjCoin* coin, u32 frames)
{
	const PickupType type = GetPickupType(coin->GetObjFlags());
	const bool forward    = coin->mSpin >= 0.0f;
	const f32 elapsed     = frames;
	if (type == PICKUP_MONEY) {
		coin->mSpin += forward ? 4.0f * DEG2RAD : -4.0f * DEG2RAD;
		const f32 pulse = 1.5f + (f32)sin(coin->mSpin);
		const f32 turn  = (8.0f * DEG2RAD) * ((forward ? pulse : -pulse) / 2.0f);
		coin->mMoveRotate.y += turn * elapsed;
	} else if (type == PICKUP_SCRAP) {
		if (forward)
			coin->mMoveRotate.y += (2.0f * DEG2RAD) * elapsed;
		else
			coin->mMoveRotate.y -= (2.0f * DEG2RAD) * elapsed;
	}

	fn_80090ED4(coin, frames);
	if (coin->mStatus.mFlags & PICKED_UP) {
		if (GetPickupType(coin->GetObjFlags()) == PICKUP_MONEY) {
			const s32 animation  = coin->mAnimId;
			const HSD_AObj* aobj = GetAObj(coin->mJObj);
			if (animation == 0)
				coin->SetAnim(2, TRUE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			else if (animation == 2 && (aobj->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)))
				coin->Release();
		} else {
			if (!(coin->mMoveScale != lbl_8020A93C))
				coin->Release();
			coin->mCollectScale -= 0.02f * elapsed;
			if (coin->mCollectScale <= 0.0f)
				coin->mCollectScale = 0.0f;
			PSVECScale(&coin->mMoveScale, &coin->mMoveScale, 1.12f * coin->mCollectScale);
		}
	}

	switch (coin->mLaunchRequest) {
	case 0:
		break;
	case 1:
		coin->mState         = 1;
		coin->mFallFrames    = 0;
		coin->mLaunchRequest = 0;
		coin->mHeading       = DEG2RAD * coin->mLaunchAngle;
		coin->mFallSpeed     = coin->mLaunchSpeed / 100.0f;
		coin->mStatus.mFlags |= IN_FLIGHT;
		break;
	}
	fn_800E11B8(coin, frames);
}
