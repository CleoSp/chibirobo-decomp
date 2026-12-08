#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h"
#include "game/wii/xobjflags.h" // first: its AnimSfx needs the real nw4r::math, ahead of xobj.h's shim
#include "game/wii/xobj.h"
#include "game/wii/animsfx.h"
#include "game/wii/ceffect.h"
#include "game/wii/cgame.h"
#include "game/wii/csound.h"
#include "game/wii/coordinfo.h"
#include "game/wii/globals.h"
#include "game/gmath.h"
#include "game/wii/stagedata.h"
#include "game/wii/cgs.h"
#include "game/wii/evt.h"
#include "game/wii/xobjchr.h"
#include "game/wii/xobjevent.h"
#include "nw4r/math/math_arithmetic.h"
#include "game/wii/cpad.h"
#include "game/wii/xobjfree.h"
#include "game/wii/cptcl.h"
#include "nw4r/snd/snd_BasicSound.h"
extern "C" {
#include <revolution/mtx.h>
#include <Dolphin/vec.h>
}
#include <math.h>
#include <stdlib.h>

// the Wii coin and item objects; the unit also owns the XObjHBox part forwards behind the coin
// code. The GameCube's xobjcoinupdate.cpp covers the coin half of this; here the item and hbox
// pieces share the file.

extern u32 gCoinHandleTable[]; // the game's coin handle table, indexed by mHandleSlot

// the money pickups' milestone sparkle effects, indexed by GetItem(); retail keeps the
// table in .data (0x803080B8): copper, silver, gold
static const struct {
	s32 mEffect;
	const char* mJoint;
} sCoinSparkles[3] = {
	{ 14, "coin_gold_body1" },
	{ 16, "coin_silver_body1" },
	{ 17, "coin_copper_body1" },
};

static inline bool IsCoinItemInRange(XObjCoin* coin, s32 first, s32 end)
{
	bool inRange = false;
	if (coin->GetItem() >= first && coin->GetItem() < end)
		inRange = true;
	return inRange;
}

/**
 * @note Address: 0x801143A0
 * @note Size: 0x44
 */
s32 XObjItem::GetFlagIndex()
{
	return GetPlacementFlagIndex(0);
}

/**
 * @note Address: 0x801143E4
 * @note Size: 0x34
 */
void XObjItem::ResetObjectState()
{
	XObj::ResetObjectState();
	mAnimId2 = -1;
}

/**
 * @note Address: 0x80114418
 * @note Size: 0xC4
 */
BOOL XObjItem::LoadFromPlacement(const CoordInfo& info)
{
	BOOL result = XObj::LoadFromPlacement(info);
	if (result && IsFlagSet())
		mStatus.mFlags &= ~0x10000ULL;
	return result;
}

/**
 * @note Address: 0x801144DC
 * @note Size: 0x88
 */
void XObjItem::UpdateObject(u32 frames)
{
	XObj::UpdateObject(frames);
	if (mAnimId2 >= 0 && IsAnimDone()) {
		SetAnim(mAnimId2, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		mAnimId2 = -1;
	}
}

/**
 * @note Address: 0x80114564
 * @note Size: 0x1DC
 * @note the kind table and the anim arguments follow the retail compare chain (0x398..0x39A
 * fall into the anim-1 group, only 0x397 adds 3 to mAnimId2)
 */
void XObjItem::SetUseAnim()
{
	switch (GetKind()) {
	case 0x90:
	case 0x135:
	case 0x136:
	case 0x1CA:
	case 0x1CB:
	case 0x283:
	case 0x398:
	case 0x399:
	case 0x39A:
		if (mAnimId2 < 0)
			mAnimId2 = GetAnimId();
		SetAnim(1, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		break;
	case 0x1B5:
		if (mAnimId2 < 0)
			mAnimId2 = 0;
		SetAnim(3, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		break;
	case 0x342:
		if (mAnimId2 < 0)
			mAnimId2 = 0;
		SetAnim(2, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		break;
	case 0x397:
		if (mAnimId2 < 0)
			mAnimId2 = GetAnimId();
		SetAnim(mAnimId2 + 3, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		break;
	}
}

/**
 * @note Address: 0x80114740
 * @note Size: 0x54
 */
void XObjCoin::InitializeObject()
{
	XObj::InitializeObject();
	for (s32 i = 0; i < 2; i++)
		mActors[i].Reset();
}

/**
 * @note Address: 0x80114794
 * @note Size: 0x44
 */
s32 XObjCoin::GetFlagIndex()
{
	return GetPlacementFlagIndex(1);
}

/**
 * @note Address: 0x801147D8
 * @note Size: 0x170
 */
void XObjCoin::ResetObjectState()
{
	XObj::ResetObjectState();
	s32 sign = (rand() & 1) ? 1 : -1;
	mPhase   = 0.13962634f; // 8 degrees
	mSpin    = sign * (0.017453292f * (f32)(rand() % 360));
	f32 end  = GetAnimEndFrame();
	if (end > 0.0f) {
		f32 frame = (f32)fmod((f32)rand(), (f64)end);
		SetAnim(mCoord.mPlacement->mStartAnim, TRUE, frame, 1.0f, 1.0f, 15.0f);
	}
	mFade               = 0.0f;
	gCoinHandleTable[0] = 0;
	mHandleSlot         = -1;
	mState              = 0;
	mParam0             = 0;
	mBouncing           = 0;
}

/**
 * @note Address: 0x80114948
 * @note Size: 0x128
 */
BOOL XObjCoin::LoadFromPlacement(const CoordInfo& info)
{
	mPlacementParam1 = info.mPlacement->mParam1;
	if (IsFlagSet())
		return TRUE;
	if (XObj::LoadFromPlacement(info)) {
		mStatus.mFlags |= 0x10000000;
		for (s32 i = 0; i < 2; i++)
			mActors[i].Create();
		return TRUE;
	}
	return FALSE;
}

/**
 * @note Address: 0x80114A70
 * @note Size: 0xAC
 */
void XObjCoin::Release()
{
	XObj::Release();
	for (s32 i = 0; i < 2; i++)
		mActors[i].Release();
}

/**
 * @note Address: 0x80114B1C
 * @note Size: 0xC2C
 * @note NONMATCHING: the collected-money branch's timed sound events and the two sound
 * actors' per-frame position/fade updates are only partially decoded; the structure below
 * follows the GameCube's file for the shared parts and the observed retail flow for the rest.
 */
void XObjCoin::UpdateObject(u32 frames)
{
	const f32 radians = 0.017453292f; // degrees to radians
	if (IsCoinItemInRange(this, 0, 100)) {
		if (mPhase > 0.13962634f) {           // spins fast for the first while, then settles at 8 degrees
			mPhase -= 0.0034906585f * frames; // 0.2 degrees a frame
			if (mPhase < 0.13962634f)
				mPhase = 0.13962634f;
		}
		f32 speed;
		if (mSpin >= 0.0f) {
			if (mPhase == 0.13962634f)
				mSpin += 0.06981317f; // 4 degrees
			speed = (1.5f + (f32)sin(mSpin)) * 0.5f;
		} else {
			if (mPhase == 0.13962634f)
				mSpin -= 0.06981317f;
			speed = -(1.5f + (f32)sin(mSpin)) * 0.5f;
		}
		mMoveRotate.y += mPhase * speed * frames;
	} else if (IsCoinItemInRange(this, 100, 200)) {
		if (mPhase > 0.034906585f) { // scrap coins settle at 2 degrees
			mPhase -= 0.0034906585f * frames;
			if (mPhase < 0.034906585f)
				mPhase = 0.034906585f;
		}
		if (mSpin >= 0.0f)
			mMoveRotate.y += mPhase * frames;
		else
			mMoveRotate.y -= mPhase * frames;
	}
	XObj::UpdateObject(frames);
	if (mStatus.mFlags & 0x4000000000000000ULL) { // picked up
		if (IsCoinItemInRange(this, 0, 100)) {
			switch (GetAnimId()) {
			case 0:
				SetAnim(2, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
				break;
			case 1:
				break;
			case 2:
				if (IsAnimDone())
					Release();
				break;
			}
		} else {
			if (mMoveScale == (Vec) { 0.0f, 0.0f, 0.0f })
				Release();
			if ((mFade -= 0.02f * frames) <= 0.0f)
				mFade = 0.0f;
			nw4r::math::VEC3Scale((nw4r::math::VEC3*)&mMoveScale, (const nw4r::math::VEC3*)&mMoveScale, 1.12f * mFade);
		}
	}
	switch (mParam0) { // a dropped coin gets its heading and fall speed
	case 0:
		break;
	case 1:
		mState      = 1;
		mFallFrames = 0;
		mParam0     = 0;
		mStatus.mFlags |= 0x100000;
		mFallSpeed = (f32)(s32)mParams[0] / 100.0f;
		mHeading   = radians * (s32)mParam1;
		break;
	}
	UpdateFallingCoin(this, frames);
	if (IsCoinItemInRange(this, 0, 100)) {
		// the pickup sparkle effects ride on anim-frame milestones of the two spins
		s32 item = GetItem();
		switch (GetAnimId()) {
		case 1: {
			if (PassedAnimFrame(2.0f) || PassedAnimFrame(8.0f) || PassedAnimFrame(14.0f) || PassedAnimFrame(20.0f) || PassedAnimFrame(26.0f)
			    || PassedAnimFrame(32.0f) || PassedAnimFrame(38.0f) || PassedAnimFrame(44.0f) || PassedAnimFrame(50.0f)
			    || PassedAnimFrame(56.0f) || PassedAnimFrame(64.0f)) {
				MtxP mtx             = GetWorldMtx(sCoinSparkles[item].mJoint);
				EffectInstance* inst = fn_800A11A4(gGame.mEvtPtcl.mEffects, sCoinSparkles[item].mEffect, 0);
				if (inst != NULL) {
					inst->mtx = mtx;
					UpdateEffectMtx(inst);
				}
			}
			break;
		}
		case 2: {
			if (PassedAnimFrame(2.0f) || PassedAnimFrame(11.0f) || PassedAnimFrame(17.0f) || PassedAnimFrame(20.0f)) {
				MtxP mtx             = GetWorldMtx(sCoinSparkles[item].mJoint);
				EffectInstance* inst = fn_800A11A4(gGame.mEvtPtcl.mEffects, sCoinSparkles[item].mEffect, 0);
				if (inst != NULL) {
					inst->mtx = mtx;
					UpdateEffectMtx(inst);
				}
			}
			break;
		}
		}
	}
	// a finished bounce sound gives its claim slot back
	if (mHandleSlot >= 0 && mActors[1].GetHandle() == NULL) {
		gCoinHandleTable[mHandleSlot] = 0;
		mHandleSlot                   = -1;
	}
	for (s32 i = 0; i < 2; i++) {
		mActors[i].Update(GetPos());
	}
}

/**
 * @note Address: 0x80115748
 * @note Size: 0x56C
 * @note NONMATCHING: same GameCube flow; the Wii tail around the actors' handles, the
 * CEvtPtcl effect at gGame.mEvtPtcl and the picked-up sound's cleanup is not fully decoded.
 */
s32 XObjCoin::OnPlayerContact(const CVec&, s32 value)
{
	if ((value & 3U) == 1)
		return value;
	if (mStatus.mFlags & 0x100000) // still falling, not collectible yet
		return 0;

	XObjChr* player = gGame.GetPlayer();
	((XObj*)player)->SetColor(1, 0, 120, 120, 0.0f);
	((XObj*)player)->SetColor(1, 0, 0, 0, 0.2f);
	mStatus.mFlags |= 0x4000000000000000ULL;
	SetFlag();

	s32 sound  = -1;
	s32 effect = -1;
	if (IsCoinItemInRange(this, 0, 100)) { // items 0..99 are money
		AdjustPlayerMoney(&player->mParams, GetPickupRewardValue(GetItem()));
		sound = 0xf6;
	} else if (IsCoinItemInRange(this, 100, 200)) { // items 100..199 are scrap
		s32 scrap = GetPickupRewardValue(GetItem() - 97);
		if (!scrap) {
			CoordInfo info(GetSpawnData(GetAnimId() + 41));
			AttrInfo attr(&info);
			scrap = GetPickupRewardValue(GetDataItem(attr.mObjData) - 97);
		}
		AddPlayerScrap(&player->mParams, scrap);
		sound = 0x190;
	} else if (IsCoinItemInRange(this, 200, 300)) { // items 200..299 are battery
		s32 reward    = GetPickupRewardValue(GetItem() - 193);
		Params& stats = player->mParams;
		stats.SetBattery(reward + stats.mBattery);
		sound  = 0xfb;
		effect = 20;
	} else if (IsCoinItemInRange(this, 300, 400)) { // items 300..399 are experience
		AdjustPlayerExperience(&player->mParams, GetPickupRewardValue(GetItem() - 292));
		sound = 0x18a;
	}
	if (effect >= 0) {
		Vec rotation         = { 0.0f, 0.0f, 0.0f };
		EffectInstance* inst = fn_800A11A4(gGame.mEvtPtcl.mEffects, effect, 1);
		if (inst != NULL) {
			inst->pos   = mMoveTranslate;
			inst->rot   = rotation;
			inst->scale = mMoveScale;
			UpdateEffectMtx(inst);
		}
	}
	if (sound >= 0 && mActors[0].GetHandle() == NULL) {
		CSound3DActor* actor = mActors[0].mActor;
		if (actor != NULL) {
			bool started = actor->detail_StartSound(&actor->mHandle, sound, NULL) == nw4r::snd::SoundStartable::START_SUCCESS;
			if (started)
				actor->mHandle.SetVolume(1.0f, 0);
		}
	}
	mFade = 1.0f;
	return 0;
}

/**
 * @note Address: 0x80115CB4
 * @note Size: 0x7C
 */
s32 XObjCoin::HandleEventCommand(s32 count, s32* args)
{
	if (count < 1)
		return 0;
	mParam0 = args[0];
	if (count < 2)
		mParam1 = 0;
	else
		mParam1 = args[1];
	// the other eight go over whatever the count
	mParams[0] = args[2];
	mParams[1] = args[3];
	mParams[2] = args[4];
	mParams[3] = args[5];
	mParams[4] = args[6];
	mParams[5] = args[7];
	mParams[6] = args[8];
	mParams[7] = args[9];
	return 0;
}

static inline void SetPosAndTarget(XObjCoin* coin, const Vec& value)
{
	coin->mMoveTranslate.Set(value);
	coin->mMoveTarget0.Set(value);
}

/**
 * @note Address: 0x80115D30
 * @note Size: 0x1E4
 */
extern "C" void UpdateFallingCoin(XObjCoin* coin, u32 frames)
{
	CVec step;
	switch (coin->mState) {
	case 0:
		break;
	case 1:
		++coin->mFallFrames;
		coin->mFallSpeed -= 0.09f * frames;
		coin->mMoveTranslate.y += coin->mFallSpeed;
		if (coin->mMoveTranslate.y <= 0.0f) {
			coin->mFallSpeed       = 0.0f;
			coin->mMoveTranslate.y = 0.0f;
			coin->mState           = 0;
			coin->mStatus.mFlags &= ~0x100000ULL;
		}
		if (coin->mFallSpeed >= -2.3f) {
			coin->mFallSpeed -= 0.36f * frames;
		} else {
			coin->mFallSpeed = -2.3f;
		}
		step.x = 0.4f * (f32)sin(coin->mHeading);
		step.z = 0.4f * (f32)cos(coin->mHeading);
		step.y = 0.0f;
		SetPosAndTarget(coin, coin->mMoveTranslate + step * (f32)frames);
		coin->SetPos(coin->mMoveTranslate);
		break;
	}
}

/**
 * @note Address: 0x80115F14
 * @note Size: 0x5C4
 * @note NONMATCHING: the pointer flick that makes a coin bounce. The first guard reads as a
 * status check, but retail dispatches it through *(gGame+0x41E4) slot _40 with this=&gGame,
 * r4=pointer and the mask in r5:r6 - GetStatusFlags(u64) has only the mask arg, so the real
 * callee's first parameter is still unknown. The two action flags (+0x2D0 of action 1,
 * +0x11F8 of action 7) and the first bounce constant's exact roles are not modelled.
 */
s32 XObjCoin::vf208(const Vec* pointer, const Vec* motion, u8 over, f32 speed)
{
	XObjChr* player;
	CSound3DActor* actor;
	if (gGame.GetStatusFlags(0x100))
		goto end;
	player = gGame.GetPlayer();
	if (player->GetAttachment() == 2)
		goto end;
	if (gGame.mMotionControlCamera.IsAction(CAMACTION_AREA) && ((CCameraActionArea*)gGame.mCameraActions.mTable[CAMACTION_AREA])->_2D0)
		goto end;
	if (gGame.mMotionControlCamera.IsAction(CAMACTION_MAP) && ((CCameraActionMap*)gGame.mCameraActions.mTable[CAMACTION_MAP])->mPointerHeld)
		goto end;
	if (_6DC == 0) // the pointer has to have swept across the bounds this frame
		goto end;
	if (!IsCoinItemInRange(this, 0, 100) && !IsCoinItemInRange(this, 100, 200))
		goto end;
	{
		const f32 radians = 0.017453292f;
		f32 absX          = nw4r::math::FAbs(motion->x);
		if (absX < 0.002f) // a flick has to pass the dead zone
			goto end;
		if (absX > 0.05f)
			absX = 0.05f;
		// the flick's direction picks the spin's reset angle: 90 or -270 degrees
		f32 prevSpin = mSpin;
		mSpin        = motion->x < 0.0f ? 1.5707964f : -4.712389f;
		if (IsCoinItemInRange(this, 0, 100)) {
			f32 strength = radians * (400.0f * absX + 8.0f);
			if (prevSpin * mSpin < 0.0f || strength > mPhase)
				mPhase = strength;
		} else if (IsCoinItemInRange(this, 100, 200)) {
			f32 strength = radians * (800.0f * absX + 2.0f);
			if (prevSpin * mSpin < 0.0f || strength > mPhase)
				mPhase = strength;
		}
		if (absX < 0.015f) // the bounce sound needs a stronger flick than the tilt
			goto end;
		if (IsCoinItemInRange(this, 0, 100)) {
			if (mActors[1].GetHandle() != NULL)
				goto end;
			actor = mActors[1].mActor;
			if (actor == NULL)
				goto end;
			if (actor->detail_StartSound(&actor->mHandle, 0x227, NULL) == nw4r::snd::SoundStartable::START_SUCCESS)
				actor->mHandle.SetVolume(1.0f, 0); // lbl_805A5404
		} else if (IsCoinItemInRange(this, 100, 200)) {
			if (mActors[1].GetHandle() != NULL)
				goto end;
			actor = mActors[1].mActor;
			if (actor == NULL)
				goto end;
			// five bounce sounds share a global claim table, one slot each
			s32 start = rand() % 5;
			for (s32 i = 0; i < 5; i++) {
				s32 idx = (start + i) % 5;
				if (gCoinHandleTable[idx] == 0) {
					gCoinHandleTable[idx] = 1;
					mHandleSlot           = idx;
					if (actor->detail_StartSound(&actor->mHandle, idx + 0x228, NULL) == nw4r::snd::SoundStartable::START_SUCCESS)
						actor->mHandle.SetVolume(1.0f, 0);
					break;
				}
			}
		}
	}
end:
	return XObj::vf208(pointer, motion, over, speed);
}

/**
 * @note Address: 0x801164D8
 * @note Size: 0x40
 */
void XObjHBox::InitializeObject()
{
	XObj::InitializeObject();
	mPart.mObj.InitializeObject();
}

/**
 * @note Address: 0x80116518
 * @note Size: 0x10
 */
void XObjHBox::ResetForNewGame()
{
	mPart.mObj.ResetForNewGame();
}

static inline void PlayBoxAnim(XObj* object, s32 id)
{
	object->SetAnim(id, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
}

static inline void SpawnBoxEffect(XObjHBox* box, u32 id)
{
	Vec rotation           = { 0.0f, 0.0f, 0.0f };
	EffectInstance* effect = fn_800A11A4(gGame.mEvtPtcl.mEffects, id, 1);
	if (effect != NULL) {
		effect->pos   = box->mMoveTranslate;
		effect->rot   = rotation;
		effect->scale = box->mMoveScale;
		UpdateEffectMtx(effect);
	}
}

/**
 * @note Address: 0x80116528
 * @note Size: 0x6C
 */
void XObjHBox::ResetObjectState()
{
	XObj::ResetObjectState();
	mLoadState = 0;
	mRing      = 0.0f;
	XObj* part = &mPart.mObj;
	part->ResetObjectState();
	mPart.mHit   = 0.0f;
	mPart.mRange = 5.0f;
	mPart.mSfx   = 0;
}

/**
 * @note Address: 0x80116594
 * @note Size: 0x130
 */
BOOL XObjHBox::LoadFromPlacement(const CoordInfo& info)
{
	switch (mLoadState) {
	case 0:
		if (XObj::LoadFromPlacement(info) == FALSE)
			break;
		mEventScript = NULL;
		++mLoadState;
		// fall through, the part starts reading right away
	case 1:
		if (mPart.mObj.LoadFromPlacement(CoordInfo(GetSpawnData(0x26)))) {
			mPart.mObj.mStatus.mFlags &= ~0x10100ULL;
			mPart.mObj.SetAnim(1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			mPart.mObj.SetPos(mMoveTranslate);
			++mLoadState;
		}
		break;
	}
	if (mLoadState > 1) {
		mLoadState = 0;
		return TRUE;
	}
	return FALSE;
}

/**
 * @note Address: 0x801166C4
 * @note Size: 0x4C
 */
void XObjHBox::Release()
{
	mPart.mObj.Release();
	XObj::Release();
	mLoadState = 0;
}

/**
 * @note Address: 0x80116710
 * @note Size: 0x89C
 */
void XObjHBox::UpdateObject(u32 frames)
{
	XObj::UpdateObject(frames);
	if (mStatus.mFlags & 0x1000000000000000ULL) { // rebuild the joint matrix from the trs
		Mtx translation, scale, yaw, pitch, roll, result;
		f32 tz = GetPos()->z;
		f32 ty = GetPos()->y;
		f32 tx = GetPos()->x;
		PSMTXTrans(translation, tx, ty, tz);
		f32 sz = GetScale()->z;
		f32 sy = GetScale()->y;
		f32 sx = GetScale()->x;
		PSMTXScale(scale, sx, sy, sz);
		PSMTXRotRad(yaw, 'y', mMoveRotate.y);
		PSMTXRotRad(pitch, 'x', mMoveRotate.x);
		PSMTXRotRad(roll, 'z', mMoveRotate.z);
		PSMTXConcat(translation, yaw, result);
		PSMTXConcat(result, roll, result);
		PSMTXConcat(result, pitch, result);
		PSMTXConcat(result, scale, result);
		SetBaseMtx(result);
	}
	if (mStatus.mFlags & 0x2000000000000000ULL) { // the opening hit
		mStatus.mFlags &= ~0x2000000000000000ULL;
		ClearBaseMtx();
		mPart.mSfx = PlayWiiSoundEffect(&gGame.mSound, 0x18f, 1.0f, 0.0f);
		PlayBoxAnim(this, 1);
		mRing = 1.0f;
		Mtx translation, yaw, scale, result;
		PSMTXTrans(translation, mMoveTranslate.x, mMoveTranslate.y, mMoveTranslate.z);
		PSMTXRotRad(yaw, 'y', mMoveRotate.y);
		PSMTXScale(scale, mMoveScale.x, mMoveScale.y, mMoveScale.z);
		PSMTXConcat(translation, yaw, result);
		PSMTXConcat(result, scale, result);
		SetBaseMtx(result);
		mPart.mObj.mStatus.mFlags |= 0x10000ULL;
		PlayBoxAnim(&mPart.mObj, 2);
		mPart.mObj.SetPos(*GetPos());
		mPart.mObj.SetRotationY(DEG2RAD * (rand() % 360));
		SpawnBoxEffect(this, 0x21);
		mFloors        = GetObjectCollisionList(mPart.mObj.mCoord.mPlacement->mObjectId);
		mFloorMasks[0] = mFloorMasks[1] = 0;
		s32 index                       = GetStagePlacementIndex(mCoord.mPlacement);
		if (index > 0)
			mEventScript = GetStageScriptByIndex(index);
		mPart.mObj.UpdateObject(frames);
	} else {
		if (GetAnimId() == 1) {
			if (IsAnimDone())
				PlayBoxAnim(this, 3);
		} else if (GetAnimId() == 3) {
			IsAnimDone();
		}
		if (mRing > 0.0f) { // the hit ring fades
			mRing -= 0.04f;
			if (mRing <= 0.0f)
				mRing = 0.0f;
		}
		if (!(mPart.mObj.mStatus.mFlags & 0x4000000000000000ULL)) {
			mPart.mObj.UpdateObject(frames);
			s32 id = mPart.mObj.GetAnimId();
			if (id > 1) {
				nw4r::g3d::ResNode joint = mPart.mObj.FindResNode("obj2");
				Vec pos                  = mPart.mObj.GetJointPos(joint);
				Vec rot                  = mPart.mObj.mMoveRotate;
				SetPos(pos);
				SetRotationY(rot.y);
			}
			switch (id) {
			case 2:
				if (mPart.mObj.IsAnimDone())
					PlayBoxAnim(&mPart.mObj, 3);
				break;
			case 3:
				if (mPart.mObj.IsAnimDone())
					PlayBoxAnim(&mPart.mObj, 4);
				break;
			case 4:
				if (mPart.mObj.IsAnimDone()) {
					PlayBoxAnim(&mPart.mObj, 5);
					SpawnBoxEffect(this, 0x2b);
				}
				break;
			case 5:
				if (mPart.mObj.IsAnimDone()) {
					PlayBoxAnim(&mPart.mObj, 5);
					mPart.mHit = 1.0f;
					mStatus.mFlags |= 0x4000000000000000ULL;
				}
				break;
			}
			if (mStatus.mFlags & 0x4000000000000000ULL) { // shrinking out
				mPart.mObj.SetAnimRate(0.0f);
				mPart.mHit -= 0.04f * frames;
				if (mPart.mHit <= 0.0f) {
					mPart.mHit = 0.0f;
					Release();
					return;
				}
				mPart.mObj.SetScale(1.12f * mPart.mHit);
				SetScale(1.12f * mPart.mHit);
			}
		}
	}
}

/**
 * @note Address: 0x80116FAC
 * @note Size: 0x5C
 */
void XObjHBox::DrawWithView(Mtx view)
{
	XObj::DrawWithView(view);
	if (mPart.mObj.mStatus.mFlags & 0x10000)
		mPart.mObj.DrawWithView(view);
}

/**
 * @note Address: 0x80117008
 * @note Size: 0x14
 */
void XObjHBox::DrawGroundShadowAt(const Vec* origin, f32 opacity)
{
	if (mPart.mObj.mStatus.mFlags & 0x10000)
		XObj::DrawGroundShadowAt(origin, opacity);
}

/**
 * @note Address: 0x8011701C
 * @note Size: 0x264
 */
void XObjHBox::DrawScreenOverlay()
{
	if (mRing > 0.0f) {
		Vec pos = { 0.0f, 0.0f, 0.0f };
		f32 x, y;
		ProjectOffsetToScreen(&pos, &x, &y, NULL, NULL);
		f32 ring  = mRing;
		f32 inner = 400.0f * ring;
		f32 outer = 400.0f * (1.0f - ring);
		gGame.mGs.mCurRenderState->SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
		// each ring is a loop over its width, and the width is one
		s32 i;
		for (i = 0; i < 1; i++) {
			DrawGsCircle(&gGame.mGs, 16, (u32)(255.0f * ring) | 0xFFFFFF00, 0xFFFFFF00, x, y, 0.0f, inner + i, inner + i, 0.0f, 0.0f, 0.0f);
		}
		for (i = 0; i < 1; i++) {
			DrawGsCircle(&gGame.mGs, 16, (u32)(255.0f * ring) | 0xFFFFFF00, 0xFFFFFF00, x, y, 0.0f, outer + i, outer + i, 0.0f, 0.0f, 0.0f);
		}
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
	}
}

/**
 * @note Address: 0x80117280
 * @note Size: 0xC0
 */
void XObjHBox::OnHitFromPosition(const Vec& pos, f32 strength)
{
	if (GetAnimId() <= 0) {
		XObj::OnHitFromPosition(pos, strength);
		if ((mStatus.mFlags & 0x04000000ULL) && strength >= (s32)GetPlayerActionParameter(31) / 100.0f) // param 31, in 1/100
			mStatus.mFlags |= 0x2000000000000000ULL;                                                    // strong enough hits open it
	}
}

/**
 * @note Address: 0x80117340
 * @note Size: 0x194
 */
s32 XObjHBox::OnPlayerContact(const CVec&, s32 flags)
{
	if ((flags & 3) == 1U) // not a new touch
		return flags;
	if (GetAnimId() == 0)
		return flags;
	mStatus.mFlags |= 0x4000000000000000ULL;
	mPart.mHit = 1.0f;
	Mtx scale, result;
	PSMTXScale(scale, 5.0f, 5.0f, 5.0f); // the part's reach, like mPart.mRange
	PSMTXConcat(mPart.mObj.GetWorldMtx("obj2"), scale, result);
	mPart.mObj.SetBaseMtx(result);
	mPart.mObj.SetAnim(0, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	PlayWiiSoundEffect(&gGame.mSound, 0x18A, 1.0f, 0.0f);
	TriggerEvent(-1, -1);
	if (mPart.mSfx != 0) {
		nw4r::snd::detail::BasicSound* sound = *(nw4r::snd::detail::BasicSound**)mPart.mSfx;
		if (sound != NULL)
			sound->Stop(0);
		mPart.mSfx = 0;
	}
	return 0;
}

/**
 * @note Address: 0x801174D4
 * @note Size: 0x44
 */
s32 XObjDust::GetFlagIndex()
{
	return GetPlacementFlagIndex(2);
}

/**
 * @note Address: 0x80117518
 * @note Size: 0x174
 */
void XObjDust::ResetObjectState()
{
	XObj::ResetObjectState();
	if (GetObjFlags() & 1) { // flag 1: the drifting dust gets a random phase
		mBaseY        = mMoveTranslate.y;
		mPhase        = fmod((f32)rand(), TWO_PI);
		mPhaseStep    = (rand() % 200 + 200) / 10000.0f;
		mBouncePhase  = 0.0f;
		mBounceHeight = 0.0f;
		mHeading      = NAN;
		mSpeed        = 0.0f;
		mFade         = 1.0f;
	}
	mEventId  = -1; // no event
	mEventArg = -1;
	mMatAnim  = NULL;
	if (HasModel() && (mStatus.mFlags & 0x1000ULL)) {
		StagePlacement* placement = mCoord.mPlacement;
		SetAnim(placement->mStartAnim, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
	}
}

/**
 * @note Address: 0x8011768C
 * @note Size: 0x24C
 */
BOOL XObjDust::LoadFromPlacement(const CoordInfo& info)
{
	mPlacementParam1 = info.mPlacement->mParam1;
	if (IsFlagSet())
		return TRUE;
	BOOL result = XObj::LoadFromPlacement(info);
	if (result) {
		mStatus.mFlags |= 0x18100000ULL;
		f32 end = GetAnimEndFrame();
		if (end > 0.0f) {
			f32 frame                 = fmod((f32)rand(), end); // a random start frame
			StagePlacement* placement = mCoord.mPlacement;
			SetAnim(placement->mStartAnim, TRUE, frame, 1.0f, 1.0f, 15.0f);
		}
		mAnimId2   = GetAnimId();
		mAnimCount = mObject.m_resFile.GetResAnmChrNumEntries();
		if (GetObjFlags() & 1) {
			f32 scale = (rand() % 100 + 100) / 100.0f; // scale 1.00-1.99
			nw4r::math::VEC3Scale((nw4r::math::VEC3*)&mMoveScale, (const nw4r::math::VEC3*)&mMoveScale, scale);
		}
		if (GetObjFlags() & 2) {
			mStartScale = mMoveScale;
		}
	}
	return result;
}

/**
 * @note Address: 0x801178D8
 * @note Size: 0xC
 */
void XObjDust::Release()
{
	mMatAnim = NULL;
	XObj::Release();
}

// the Wii's dust pile update and billboard half. The GameCube keeps the whole dust object in
// xobjdust.cpp; on the Wii the flag/reset/placement half comes earlier in this file, behind the
// hbox's hit handling, and the event/billboard functions are free-standing. fn_80118058 is the
// billboard body DrawObjectEffects shares, and SetAnim a passthrough to XObj::SetAnim.

extern "C" BOOL UpdateDriftingDust(XObjDust* dust, u32 frames);
extern "C" BOOL UpdateDustEvent(XObjDust* dust, u32 frames);
extern "C" void fn_80118058(XObjDust* dust, s32);

/**
 * @note Address: 0x801178E4
 * @note Size: 0x148
 */
void XObjDust::UpdateObject(u32 frames)
{
	XObj::UpdateObject(frames);
	if (GetObjFlags() & 1) {
		if (UpdateDriftingDust(this, frames)) {
			Release();
			SetFlag();
		}
	}
	if (GetObjFlags() & 2) {
		if (UpdateDustEvent(this, frames)) {
			Release();
			SetFlag();
		}
	}
}

// A stick flick sends loose dust hopping; the Wii inlines it into UpdateDriftingDust.
static inline BOOL CheckDustScatterHeading(XObjDust* dust)
{
	if (__fpclassifyf(dust->mHeading) == FP_NAN) {
		if (gGame.GetPlayer()->GetAnimId() == 0x27) { // the player's anim that scatters dust
			CVec* pos    = gGame.GetPlayer()->GetPos();
			f32 z        = dust->mMoveTranslate.z - pos->z;
			f32 x        = dust->mMoveTranslate.x - pos->x;
			dust->mSpeed = nw4r::math::FSqrt(x * x + z * z);
			if (dust->mSpeed < 20.0f) { // only close dust scatters
				pos            = gGame.GetPlayer()->GetPos();
				dust->mHeading = atan2(dust->mMoveTranslate.x - pos->x, dust->mMoveTranslate.z - pos->z);
				dust->mSpeed   = 0.2f * (25.0f - dust->mSpeed); // away from the player, capped at 2
				if (dust->mSpeed > 2.0f) {
					dust->mSpeed = 2.0f;
				}
				dust->mStatus.mFlags |= 0x4000000000000000ULL;
				dust->mEventArg = 2002;
				return TRUE;
			}
		}
		return FALSE;
	}
	return TRUE;
}

// NONMATCHING: retail loads mPhase into f0 and copies it to f1 for fmod; ours loads f1
// directly, one instruction short
/**
 * @note Address: 0x80117A2C
 * @note Size: 0x3D4
 */
extern "C" BOOL UpdateDriftingDust(XObjDust* dust, u32 frames)
{
	dust->mPhase = fmod(dust->mPhaseStep * frames + dust->mPhase, TWO_PI);
	if (0.0f != dust->mBouncePhase) {
		if ((dust->mBouncePhase += 0.02f * frames) > PI) { // one half-sine bounce
			dust->mBouncePhase  = 0.0f;
			dust->mBounceHeight = 0.0f;
		}
	}
	f32 bounce             = sin(dust->mBouncePhase);
	f32 bob                = sin(dust->mPhase);
	dust->mMoveTranslate.y = dust->mBounceHeight * bounce + (0.8f * bob + dust->mBaseY);
	if (CheckDustScatterHeading(dust)) {
		if (dust->mSpeed > 0.0f) {
			f32 speed    = dust->mSpeed - 0.05f * frames;
			dust->mSpeed = speed;
			if (speed <= 0.0f) {
				dust->mSpeed = 0.0f;
			}
		}
		f32 x = sin(dust->mHeading);
		dust->mMoveTranslate.x += dust->mSpeed * x;
		f32 z = cos(dust->mHeading);
		dust->mMoveTranslate.z += dust->mSpeed * z;
	}
	if (dust->mStatus.mFlags & 0x4000000000000000ULL) { // scattered dust fades out
		f32 opacity = dust->mFade - 0.02f * frames;
		dust->mFade = opacity;
		if (opacity <= 0.0f) {
			dust->mFade = 0.0f;
		}
		// retail has the scale inline as paired-single code (psq_l/ps_muls0)
		nw4r::math::VEC3Scale((nw4r::math::VEC3*)&dust->mMoveScale, (const nw4r::math::VEC3*)&dust->mMoveScale, 1.12f * dust->mFade);
		if (0.0f == PSVECMag(&dust->mMoveScale)) { // fully gone
			if (dust->mStatus.mFlags & 0xC0000000000ULL) {
				dust->TriggerEvent(dust->mEventId, dust->mEventArg); // flagged dust fires its event on removal
			}
			return TRUE;
		}
	}
	return FALSE;
}

// event 16 waits for its own anim, event 56 shrinks it towards mTo while chibi robo plays anim 0x8C0
// NONMATCHING: regalloc, the event script, id and arg land in r30/r29/r28 in retail, r28/r30/r29 here
/**
 * @note Address: 0x80117E00
 * @note Size: 0x1C0
 */
extern "C" BOOL UpdateDustEvent(XObjDust* dust, u32)
{
	if (dust->mStatus.mFlags & 0x4000000000000000ULL) {
		if (dust->mEventId == 16) {
			if (dust->IsAnimDone()) {
				if (dust->mStatus.mFlags & 0xC0000000000ULL) {
					dust->TriggerEvent(dust->mEventId, dust->mEventArg);
				}
				return TRUE;
			}
		} else if (dust->mEventId == 56) {
			if (gGame.GetPlayer()->GetAnimId() == 0x8C0) {
				XObjChr* player = gGame.GetPlayer();
				if (player->IsAnimDone()) {
					return TRUE;
				}
				f32 end                = player->GetAnimEndFrame();
				f32 frame              = player->GetAnimFrame();
				f32 t                  = 1.0f - frame / end;
				dust->mMoveTranslate.x = t * (dust->mFrom.x - dust->mTo.x) + dust->mTo.x;
				dust->mMoveTranslate.z = t * (dust->mFrom.z - dust->mTo.z) + dust->mTo.z;
				dust->mMoveScale.Set(dust->mStartScale.x * t, dust->mStartScale.y * t, dust->mStartScale.z * t);
			}
		}
	}
	return FALSE;
}

/**
 * @note Address: 0x80117FC0
 * @note Size: 0x60
 */
void XObjDust::DrawWithView(Mtx view)
{
	if (GetObjFlags() & 2) { // flags 2 and 4 draw normally
		XObj::DrawWithView(view);
	} else if (GetObjFlags() & 4) {
		XObj::DrawWithView(view);
	}
}

/**
 * @note Address: 0x80118020
 * @note Size: 0x38
 */
void XObjDust::DrawObjectEffects()
{
	if (GetObjFlags() & 1) {
		fn_80118058(this, 0);
	}
}

// DrawObjectEffects' body as a shared free function; the second argument goes unread in the
// retail body: what selects it is undecoded
/**
 * @note Address: 0x80118058
 * @note Size: 0x17C
 */
extern "C" void fn_80118058(XObjDust* dust, s32)
{
	gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
	gGame.mGs.mBillboardEnabled = TRUE;
	f32 width                   = 8.0f * dust->mMoveScale.x; // the billboard's base size
	f32 height                  = 8.0f * dust->mMoveScale.y;
	u32 color;
	if (__fpclassifyf(dust->mHeading) != FP_NAN) {
		color = 0xC8C8C800;
	} else if (dust->mStatus.mFlags & 0x4000000000000000ULL) { // a different tint while the hit flag is set
		color = 0xC8646400;
	} else {
		color = 0xC8C8C800;
	}
	s32 alpha = (s32)(255.0f * dust->mFade);
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	Vec rotation = { 0.0f, 0.0f, 0.0f };
	DrawGsCircle(&gGame.mGs, 16, color | (u8)alpha, color, dust->mMoveTranslate.x, dust->mMoveTranslate.y, dust->mMoveTranslate.z, width,
	             height, rotation.x, rotation.y, rotation.z);
	gGame.mGs.mBillboardEnabled = FALSE;
}

/**
 * @note Address: 0x801181D4
 * @note Size: 0x4
 */
void XObjDust::SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate)
{
	XObj::SetAnim(id, force, frame, rate, blend, blendRate);
}

// A stick flick sends loose dust hopping.
/**
 * @note Address: 0x801181D8
 * @note Size: 0x188
 */
s32 XObjDust::OnPlayerContact(const CVec&, s32 flags)
{
	if ((flags & 3u) == 1) {
		return flags;
	}
	if (GetObjFlags() & 1) {
		if (0.0f == mBouncePhase) {
			CPad pad(0);
			mBouncePhase  = DEG2RAD;
			f32 x         = pad.mPad->mStick.x;
			f32 y         = pad.mPad->mStick.y;
			f32 magnitude = nw4r::math::FSqrt(x * x + y * y);
			f32 height    = (rand() % 400 + 400) / 100.0f;
			mBounceHeight = height * magnitude;
		}
	}
	return 0;
}

// the dust pile's two item/hit reactions and the plain object's state half. The
// GameCube's xobjfreeevent.cpp carries the same functions; the Wii keeps the code
// against its own signatures (six-argument SetAnim, GetEventScript vtable read)

/**
 * @note Address: 0x80118360
 * @note Size: 0x1BC
 */
void XObjDust::OnHitFromPosition(const Vec& position, f32 strength)
{
	if (GetObjFlags() & 1) {
		mStatus.mFlags |= 0x4000000000000000ULL;
		if (strength >= (s32)GetPlayerActionParameter(31) / 100.0f)
			mEventArg = 2001;
		else
			mEventArg = 2000;
	} else if (mStatus.mFlags & 0x0000080000000000ULL) {
		if (strength >= (s32)GetPlayerActionParameter(31) / 100.0f)
			TriggerEvent(-1, 2001);
		else
			TriggerEvent(-1, 2000);
	}
}

// NONMATCHING: regalloc, the event script, id and arg land in r31/r27/r28 in retail, r27/r28/r31 here
/**
 * @note Address: 0x8011851C
 * @note Size: 0x264
 */
BOOL XObjDust::OnItemUsed(const Vec* position, s32 kind)
{
	if ((GetObjFlags() & 2) && kind == 16) {
		if (GetObjFlags() & 0x10) {
			mAnimId2++;
			SetAnim(mAnimId2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			if (mAnimId2 >= mAnimCount - 1) {
				mStatus.mFlags |= 0x4000000000000000ULL;
				mEventId = kind;
			}
		} else
			return FALSE;
	} else if ((GetObjFlags() & 2) && kind == 56) {
		if (GetObjFlags() & 0x20) {
			mFrom.x = mMoveTranslate.x;
			mFrom.y = mMoveTranslate.y;
			mFrom.z = mMoveTranslate.z;
			mTo.x   = position->x;
			mTo.y   = position->y;
			mTo.z   = position->z;
			mStatus.mFlags |= 0x4000000000000000ULL;
			mEventId = kind;
			if (mStatus.mFlags & 0x00000C0000000000ULL)
				TriggerEvent(mEventId, mEventArg);
		} else
			return FALSE;
	} else if (mStatus.mFlags & 0x0000040000000000ULL) {
		TriggerEvent(kind, -1);
	} else
		return FALSE;
	return TRUE;
}

// NONMATCHING: retail loads _168 once into r3 for the test; ours loads it into r0 and again into r3
/**
 * @note Address: 0x80118780
 * @note Size: 0xD4
 */
void XObjFree::ResetObjectState()
{
	XObj::ResetObjectState();
	if (mAttr.mObjData != NULL) {
		mLife = (s16)GetObjFlags();
	}
	mMatAnim = NULL;
	if (HasModel() && (mStatus.mFlags & 0x1000ULL)) {
		SetAnim(mCoord.mPlacement->mStartAnim, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
	}
}

/**
 * @note Address: 0x80118854
 * @note Size: 0xC
 */
void XObjFree::Release()
{
	mMatAnim = NULL;
	XObj::Release();
}

// the plain object's burst update and hit overlay. The GameCube's xobjfreeupdate.cpp
// carries the same body; the Wii reads the particle position through GetPos() and its
// anim-end flag through the IsAnimDone virtual. The unit also hosts the coin's two
// sound fades (the vtable's _20C/_210 slots point here) and owns the three per-kind
// collection flags its __sinit registers

extern s32 gRefreshRate;

// the per-kind collection flags, one CEvtFlags each; the item, coin and dust ctors
// point their mFlags at these, and the unit's __sinit registers them in this order.
// gCoinHandleTable sits between the coin and dust flags in .bss (auto bss order)
CEvtFlags gItemEventFlags;
CEvtFlags gCoinEventFlags;
u32 gCoinHandleTable[5];
CEvtFlags gDustEventFlags;

// NONMATCHING: float regalloc in the burst loop, f25-f28 rotate against retail
/**
 * @note Address: 0x80118860
 * @note Size: 0x408
 */
void XObjFree::UpdateObject(u32 frames)
{
	XObj::UpdateObject(frames);
	if (mStatus.mFlags & 0x2000000000000000ULL) {
		mStatus.mFlags &= ~0x2000000000000000ULL;
		mStatus.mFlags |= 0x4000000000000000ULL;
		SetAnim(1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		SetColor(1, 200, 200, 200, 0.0f);
		SetColor(1, 0, 0, 0, 0.4f);
		for (s32 i = 0; i < 10; ++i) {
			f32 angle    = DEG2RAD * (rand() % 360);
			f32 sinAngle = (f32)sin(angle);
			f32 x        = sinAngle * (rand() % 100) / 150.0f;
			f32 cosAngle = (f32)cos(angle);
			f32 z        = cosAngle * (rand() % 100) / 150.0f;
			f32 y        = (rand() % 100) / 200.0f;
			Vec position = *GetPos();
			position.x += x * (rand() % 100) / 100.0f;
			position.z += z * (rand() % 100) / 100.0f;
			SpawnPoolParticle(&gGame.GetPlayer()->mDust.mPtcl, &position, &(Vec) { 20.0f, 20.0f, 1.0f }, &(Vec) { x, y, z }, 0xFFFFFFF0);
		}
		mFlash = 1.0f;
	}
	if (mStatus.mFlags & 0x4000000000000000ULL) {
		if (IsAnimDone())
			ClearAnim();
		if (mFlash > 0.0f) {
			if ((mFlash -= 0.04f) <= 0.0f)
				Release();
		}
	}
}

/**
 * @note Address: 0x80118C68
 * @note Size: 0x278
 */
void XObjFree::DrawScreenOverlay()
{
	// NONMATCHING: retail zeroes a second 12-byte local beside pos (stw 0x10/0x14/0x18):
	// an unnamed Vec the source had; a Vec[2] spelling gets the stores back but moves the
	// vcall's vptr loads, so the plain Vec scores higher.
	XObj::DrawScreenOverlay();
	if ((mStatus.mFlags & 0x4000000000000000ULL) && mFlash > 0.0f) {
		Vec pos = { 0.0f, 0.0f, 0.0f };
		f32 x, y;
		ProjectOffsetToScreen(&pos, &x, &y, NULL, NULL);
		f32 flash = mFlash;
		f32 inner = 400.0f * flash;
		f32 outer = 400.0f * (1.0f - flash);
		gGame.mGs.mCurRenderState->SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
		s32 i;
		for (i = 0; i < 1; i++) {
			DrawGsCircle(&gGame.mGs, 16, (u32)(255.0f * flash) | 0xFFFFFF00, 0xFFFFFF00, x, y, 0.0f, inner + i, inner + i, 0.0f, 0.0f,
			             0.0f);
		}
		for (i = 0; i < 1; i++) {
			DrawGsCircle(&gGame.mGs, 16, (u32)(255.0f * flash) | 0xFFFFFF00, 0xFFFFFF00, x, y, 0.0f, outer + i, outer + i, 0.0f, 0.0f,
			             0.0f);
		}
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
	}
}

/**
 * @note Address: 0x80118EE0
 * @note Size: 0x4
 */
void XObjFree::SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate)
{
	XObj::SetAnim(id, force, frame, rate, blend, blendRate);
}

/**
 * @note Address: 0x80118EE4
 * @note Size: 0x78
 */
void XObjFree::OnHitFromPosition(const Vec& position, f32 strength)
{
	XObj::OnHitFromPosition(position, strength);
	if (mStatus.mFlags & 0x04000000ULL) {
		f32 remaining = mLife - strength;
		mLife         = remaining;
		if (remaining <= 0.0f)
			mStatus.mFlags |= 0x2000000000000000ULL;
	}
}

// NONMATCHING: regalloc, retail keeps the actor in r27 and the handle in r3; ours swaps them
/**
 * @note Address: 0x80118F5C
 * @note Size: 0x10C
 */
void XObjCoin::ResumeSounds(f32 fade)
{
	for (s32 i = 0; i < 2; i++) {
		CSoundHandle* handle = mActors[i].GetHandle();
		if (handle != NULL && mActors[i].mActor != NULL) {
			handle->Resume((s32)(gRefreshRate * fade));
		}
	}
}

// NONMATCHING: as ResumeSounds
/**
 * @note Address: 0x80119068
 * @note Size: 0x10C
 */
void XObjCoin::PauseSounds(f32 fade)
{
	for (s32 i = 0; i < 2; i++) {
		CSoundHandle* handle = mActors[i].GetHandle();
		if (handle != NULL && mActors[i].mActor != NULL) {
			handle->Pause((s32)(gRefreshRate * fade));
		}
	}
}
