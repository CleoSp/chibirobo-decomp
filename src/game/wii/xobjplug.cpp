#include "game/wii/xobjattachment.h"
#include "game/wii/cgame.h"
#include "game/wii/ceffect.h"
#include "game/wii/xobj.h"
#include "game/wii/stagedata.h"
#include "game/wii/ut.h"
#include "game/wii/xobjchr.h"
#include "game/gmath.h"
#include "nw4r/math/math_arithmetic.h"
#include <math.h>
#include <stdlib.h>

// the plug object and its cord effects, the GameCube's xobjplugload.cpp and
// objb_plug.cpp in one unit. The Wii build keeps a joint matrix and a roll for
// the carried plug where the GameCube re-parented a HSD_JObj.

extern "C" {
// the cord's spark pass, the GameCube ran it inside UpdateObject
void fn_801105D4(XObjPlug* plug, u32 frames);
}

/**
 * @note Address: 0x8010F944
 * @note Size: 0x7C
 */
void XObjPlug::InitializeObject()
{
	XObj::InitializeObject();
	InitPlugCord(&mCord, 20, 0.0f, 0.0f, 0.0f, 0.5f);
	mCord.mColor = 0x141414FF;
	mCord._60    = 0x141414FF;
	mCord.mWidth = 0.2f;
	mLoadState   = 0;
	mWire.InitializeObject();
}

/**
 * @note Address: 0x8010F9C0
 * @note Size: 0x8
 */
extern "C" void SetPlugCordSpeed(XObjPlug* plug, f32 speed)
{
	plug->mCord.mSpeed = speed;
}

/**
 * @note Address: 0x8010F9C8
 * @note Size: 0x28
 */
void XObjPlug::ResetForNewGame()
{
	mStatus.mFlags &= ~0x0400000000000000ULL;
}

/**
 * @note Address: 0x8010F9F0
 * @note Size: 0xE8
 */
// NONMATCHING: retail copies *GetPos() to a stack Vec before loading x/y/z into f1..f3
void XObjPlug::ResetObjectState()
{
	XObj::ResetObjectState();
	mConnection = 0;
	if (mStatus.mFlags & 1) {
		const Vec& position = *gGame.GetPlayer()->GetPos();
		ResetPlugCordPoints(&mCord, position.x, position.y, position.z);
		mPlugRot = 0.0f;
	}
	SetPlugCordEndpointSource(&mCord, 0, &mCordAnchor);
	SetPlugCordEndpointSource(&mCord, 1, NULL);
	SetPlugCordEndpointSource(&mCord, 2, NULL);
	mCordEndsPinned = 0;
	mWire.ResetObjectState();
	mWire.mSparkMode = -1;
}

/**
 * @note Address: 0x8010FAD8
 * @note Size: 0x104
 */
// NONMATCHING: retail copies *GetPos() to a stack Vec before loading x/y/z into f1..f3
BOOL XObjPlug::LoadFromPlacement(const CoordInfo& info)
{
	switch (mLoadState) {
	case 0:
		if (!XObj::LoadFromPlacement(info)) {
			break;
		}
		mLoadState++;
		// fall through
	case 1: {
		CoordInfo info2(GetSpawnData(16));
		if (mWire.LoadFromPlacement(info2)) {
			const Vec& position = *gGame.GetPlayer()->GetPos();
			ResetPlugCordPoints(&mCord, position.x, position.y, position.z);
			mLoadState++;
		}
		break;
	}
	}
	return mLoadState > 1;
}

/**
 * @note Address: 0x8010FBDC
 * @note Size: 0x4C
 */
void XObjPlug::Release()
{
	mWire.Release();
	XObj::Release();
	mLoadState = 0;
}

/**
 * @note Address: 0x8010FC28
 * @note Size: 0x154
 */
// NONMATCHING: retail keeps the offset in a function static built once under a guard
extern "C" void GetPlayerPlugCordAnchorTransform(void* object, Vec* position, Vec* rotation, Vec* scale)
{
	Mtx matrix;
	nw4r::g3d::ResNode node = gGame.GetPlayer()->FindResNode("code_cause_model");
	if (node.IsValid()) {
		PSMTXCopy(gGame.GetPlayer()->GetWorldMtx(node), matrix);
	}
	if (position != NULL) {
		Vec offset = { 0.0f, 0.0f, -0.4f };
		PSMTXMultVec(matrix, &offset, position);
	}
	if (rotation != NULL) {
		Vec zero  = { 0.0f, 0.0f, 0.0f };
		*rotation = zero;
	}
	if (scale != NULL) {
		HSD_MtxGetScale(matrix, scale);
	}
}

// the GameCube's UpdateObject: the carried and the connected plug pin both cord ends to
// the "cord_connect" joint, the free plug hangs from the cord's tip
/**
 * @note Address: 0x8010FD7C
 * @note Size: 0x5EC
 */
// NONMATCHING: retail writes the pin block out twice (carried/connected), calls GetPlayerPlugCordAnchorTransform
// where ours expands it, ors the tint alpha last, and duplicates the XObj::UpdateObject/fn_801105D4 tail across
// all three branches (R24J01 0x8011008C..0x80110098, 0x801100B4..0x801100C0, 0x80110318..0x80110324)
void XObjPlug::UpdateObject(u32 frames)
{
	if (mStatus.mFlags & 1) {
		GetPlayerPlugCordAnchorTransform(this, &mCordAnchor, NULL, NULL);
		if ((mStatus.mFlags & 0x0400000000000000ULL) || mConnection != 0) {
			if (mCordEndsPinned == 0) {
				SetPlugCordEndpointSource(&mCord, 1, &mCordJointPos);
				SetPlugCordEndpointSource(&mCord, 2, &mCordJointTip);
				mCordEndsPinned = 1;
			}
			Mtx matrix;
			nw4r::g3d::ResNode node = FindResNode("cord_connect");
			PSMTXCopy(GetWorldMtx(node), matrix);
			mCordJointPos.x = matrix[0][3];
			mCordJointPos.y = matrix[1][3];
			mCordJointPos.z = matrix[2][3];
			Vec tip         = { 0.0f, 0.0f, 5.0f };
			PSMTXMultVec(matrix, &tip, &mCordJointTip);
		} else {
			if (mCordEndsPinned == 1) {
				SetPlugCordEndpointSource(&mCord, 1, NULL);
				SetPlugCordEndpointSource(&mCord, 2, NULL);
				mCordEndsPinned = 0;
			}
		}
		const Vec& tint = mAnmQueue.mColorStep[1].mValue;
		mCord.mColor = mCord._60 = ((u32)tint.x << 24) | ((u32)tint.y << 16) | ((u32)tint.z << 8) | 0xff; // tint rgb at full alpha
		UpdatePlugCordSimulation(&mCord, frames);
	} else {
		ResetObjectState();
	}
	mWire.UpdateObject(frames);
	if (mStatus.mFlags & 1) {
		if (!(mStatus.mFlags & 0x0400000000000000ULL) && mConnection == 0) {
			Vec pos = GetPlugCordPointPosition(&mCord, 18); // the plug follows the cord's free end
			SetPos(pos);
			CVec tip, base, rot;
			tip       = GetPlugCordPointPosition(&mCord, 19);
			base      = GetPlugCordPointPosition(&mCord, 18);
			rot.y     = atan2(tip.x - base.x, tip.z - base.z); // the heading of the cord's last span
			f32 dy    = tip.y - base.y;
			f32 dz    = tip.z - base.z;
			f32 dx    = tip.x - base.x;
			f32 pitch = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
			rot.x     = dy < 0 ? HALF_PI - pitch : pitch - HALF_PI;
			rot.z     = 0;
			SetRot(rot);
			Mtx m;
			HSD_MtxSRT(m, &mMoveScale, &rot, &pos);
			Vec offset = { 0, -0.2f, 0 }; // sits 0.2 under the joint
			PSMTXMultVec(m, &offset, &offset);
			SetPos(offset);
		}
		XObj::UpdateObject(frames);
		fn_801105D4(this, frames);
	}
}

/**
 * @note Address: 0x80110368
 * @note Size: 0x34
 */
extern "C" CVec GetPlugCordPointPosition(const XObjPlugCord* cord, s32 index)
{
	return cord->mPoints[index].mPos;
}

/**
 * @note Address: 0x8011039C
 * @note Size: 0x74
 */
void XObjPlug::DrawWithView(Mtx view)
{
	XObj::DrawWithView(view);
	mWire.DrawWithView(view);
	if (mObject.m_pScnMdl != NULL) {
		DrawPlugCordSegments(&mCord, view, 1.0f, 1.0f, 1.0f);
	}
}

/**
 * @note Address: 0x80110410
 * @note Size: 0x68
 */
void XObjPlug::DrawReflection(Mtx view)
{
	DrawWithView(view);
	if (mObject.m_pScnMdl != NULL) {
		DrawPlugCordSegments(&mCord, view, 1.0f, 1.0f, 1.0f);
	}
}

/**
 * @note Address: 0x80110478
 * @note Size: 0xC4
 */
void XObjPlug::DrawGroundShadow(f32 opacity)
{
	mCord.mColor = 0x14141440;
	mCord._60    = 0x14141440;
	mCord.mWidth = 0.15f;
	if (mObject.m_pScnMdl != NULL) {
		if (gGame.mGs.mCurRenderState != NULL) {
			gGame.mGs.mCurRenderState->Apply();
		}
		if (gGame.mGs.mCurTevStage != NULL) {
			gGame.mGs.mCurTevStage->Apply();
		}
		if (gGame.mGs.mCurChannel != NULL) {
			gGame.mGs.mCurChannel->Apply();
		}
		DrawPlugCordSegments(&mCord, NULL, 1.0f, 1.0f, 1.0f);
	}
	mCord.mColor = 0x141414FF;
	mCord._60    = 0x141414FF;
	mCord.mWidth = 0.2f;
}

/**
 * @note Address: 0x8011053C
 * @note Size: 0x34
 */
void XObjPlug::DrawObjectEffects()
{
	if (mObject.m_pScnMdl != NULL) {
		DrawPlugCordNodes(&mCord, gGame.mGs.mCamera->mViewMtx, 1.0f, 1.0f, 1.0f);
	}
}

/**
 * @note Address: 0x80110570
 * @note Size: 0x54
 */
void XObjPlug::SetDestinationAlpha(BOOL enabled, u8 value)
{
	XObj::SetDestinationAlpha(enabled, value);
	SetPlugCordAlphaMode(&mCord, enabled, value);
}

/**
 * @note Address: 0x801105C4
 * @note Size: 0x10
 */
extern "C" void fn_801105C4(XObjPlug* plug, s32 mode)
{
	plug->mWire.mSparkMode  = mode;
	plug->mWire.mSparkTimer = -1;
}

// the GameCube's spark block inside UpdateObject: when the wire sparks it fires a
// one-shot sizzle effect and plays the two crackle sounds alternately
/**
 * @note Address: 0x801105D4
 * @note Size: 0x1D8
 */
extern "C" void fn_801105D4(XObjPlug* plug, u32 frames)
{
	if (plug->mWire.mSparkMode == 0) {
		if (plug->mWire.mSparkTimer < 0) {
			Vec pos, scale;
			pos = *plug->GetPos();
			CVec cvec(0.5f, 0.5f, 0.5f);
			scale                = cvec;
			Vec rotation         = { 0, 0, 0 };
			EffectInstance* inst = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x1a, 1);
			if (inst != NULL) {
				inst->pos   = pos;
				inst->rot   = rotation;
				inst->scale = scale;
				UpdateEffectMtx(inst);
			}
			plug->mWire.mSparkTimer += rand() % 10 + 16;
		}
		if (!IsWiiSfxPlaying(&gGame.mSound, 0x168) && !IsWiiSfxPlaying(&gGame.mSound, 0x169)) {
			if (plug->mWire.mSparkTimer % 2 != 0) {
				PlayWiiSoundEffect(&gGame.mSound, 0x168, 1.0f, 0.0f);
			} else {
				PlayWiiSoundEffect(&gGame.mSound, 0x169, 1.0f, 0.0f);
			}
		}
		plug->mWire.mSparkTimer -= frames;
	}
}

/**
 * @note Address: 0x801107AC
 * @note Size: 0xC
 */
extern "C" void fn_801107AC(XObjPlug* plug)
{
	plug->mWire.mSparkMode = -1;
}

// the GameCube's ExecCallbackB: while carried the plug joint follows the player's
// world matrix rolled by mPlugRot, while connected it reuses the stored matrix
/**
 * @note Address: 0x801107B8
 * @note Size: 0x150
 */
void XObjPlug::ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
	XObj::ExecCallbackB(pManip, mdl, pFuncObj);
	if (pFuncObj->GetCallbackNodeID() == 0) {
		nw4r::g3d::ResNode node = GetResNode("plug_model");
		if (node.IsValid()) {
			pFuncObj->SetCallbackNodeID(node.GetID());
		}
	} else {
		if (mStatus.mFlags & 0x0400000000000000ULL) {
			nw4r::math::MTX34 playerMtx;
			Mtx rot;
			PSMTXCopy(fn_800E59DC(gGame.GetPlayer()), playerMtx);
			PSMTXRotRad(rot, 'z', mPlugRot);
			PSMTXConcat(playerMtx, rot, playerMtx);
			pManip->SetMtx(playerMtx);
			PSMTXCopy(playerMtx, mPlugMtx);
		} else if (mConnection != 0) {
			pManip->SetMtx((const nw4r::math::MTX34*)mPlugMtx);
		}
	}
}

namespace {

// retires the instance's effect when there is one
static inline void KillInstance(EffectInstance* inst)
{
	if (inst != NULL) {
		RetireEffect(&inst->handle, FALSE);
	}
}

// the GameCube's KillGen: on the Wii a generator is an event-effect instance, so the
// retail code shows the caller's own guard in front of the guarded call
static inline void KillGen(EffectInstance*& gen)
{
	if (gen != NULL) {
		KillInstance(gen);
		gen = NULL;
	}
}

} // namespace

/**
 * @note Address: 0x80110908
 * @note Size: 0x60
 */
void XObjWireEff::ResetObjectState()
{
	XObj::ResetObjectState();
	mStatus.mFlags &= ~0x10000ULL;
	mAnim      = -1;
	mEffect    = -1;
	mGenerator = NULL;
}

/**
 * @note Address: 0x80110968
 * @note Size: 0x80
 */
void XObjWireEff::Release()
{
	mStatus.mFlags &= ~0x10000ULL;
	mAnim   = -1;
	mEffect = -1;
	KillGen(mGenerator);
	XObj::Release();
}

/**
 * @note Address: 0x801109E8
 * @note Size: 0x2C
 */
void XObjWireEff::UpdateObject(u32 frames)
{
	if ((mStatus.mFlags & 1) && (mAnim >= 0 || mEffect >= 0)) {
		XObj::UpdateObject(frames);
	}
}

/**
 * @note Address: 0x80110A14
 * @note Size: 0x1C
 */
void XObjWireEff::DrawWithView(Mtx view)
{
	if ((mStatus.mFlags & 1) && (mStatus.mFlags & 0x10000)) {
		XObj::DrawWithView(view);
	}
}

// the GameCube's ConfigureWireEffect: an anim index, an event effect index, a
// rate and a packed color; either side may stay off with -1
/**
 * @note Address: 0x80110A30
 * @note Size: 0x174
 */
// NONMATCHING: retail retires the old effect in each branch of the effect test
extern "C" void ConfigurePlugWireEffect(XObjWireEff* object, s32 anim, s32 effect, f32 rate, u32 color)
{
	object->mAnim   = anim;
	object->mEffect = effect;
	object->mRate   = rate;
	if (object->mAnim >= 0) {
		object->mStatus.mFlags |= 0x10000ULL;
		object->SetAnim(object->mAnim, FALSE, 0.0f, object->mRate, 0.0f, 15.0f);
	} else {
		object->mStatus.mFlags &= ~0x10000ULL;
	}
	const bool createEffect = object->mEffect >= 0;
	KillGen(object->mGenerator);
	if (createEffect) {
		MtxP worldMtx        = object->GetWorldMtx();
		EffectInstance* inst = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x52, 1);
		if (inst != NULL) {
			inst->mtx = worldMtx;
			UpdateEffectMtx(inst);
		}
		object->mGenerator = inst;
	}
	object->SetColor(0, color >> 24, color >> 16, color >> 8, 0.0f);
}

/**
 * @note Address: 0x80110BA4
 * @note Size: 0x78
 */
extern "C" void ClearWireEffect(XObjWireEff* object)
{
	object->mStatus.mFlags &= ~0x10000ULL;
	object->mAnim   = -1;
	object->mEffect = -1;
	KillGen(object->mGenerator);
}
