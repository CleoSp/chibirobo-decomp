// xobj.cpp, .text 0x800AC07C-0x800BD6B4. The XObj core methods come first, up to 0x800B1558: the object's
// init/reset pair, its placement load, release, update, the draw dispatch virtuals, the
// material helpers, the animation set/clear pair and the floor-collision test. The Wii
// source is the GameCube's obja.cpp carried over onto the nw4r model and queue types.
#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h" // the Wii MSL's fpclassify, out of line
#include "game/wii/xobjflags.h"                                     // first: its AnimSfx needs the real nw4r::math, ahead of xobj.h's shim
#include "game/wii/spiderplacement.h"
#include "game/wii/xobj.h"
#include "game/wii/cgame.h"
#include "game/wii/xobj_ut2.h"
#include "game/wii/cvec.h"
#include "game/wii/evt.h"
#include "game/gmath.h"
#include "game/wii/globals.h"
#include "game/wii/stagedata.h"
#include "nw4r/math/math_arithmetic.h"
#include "revolution/mtx.h"
#include "game/wii/cfile.h"
#include <math.h>
#include <cmath>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/wii/xobjchr.h"
#include "nw4r/NW4RAssert.hpp"
#include "game/wii/cursor.h"
#include "game/wii/ceffect.h"
#include "game/wii/ut.h"

using namespace nw4r::g3d;

extern "C" BOOL fn_800AD498(XObj* obj);
extern "C" void fn_800AF51C(XObj* obj);
extern f32 gScreenWidthScale;
extern s32 gScreenLeft, gScreenRight, gScreenTop, gScreenBottom;
extern CustomShadow gCustomShadow;

static inline u32 ShadowSize(XObj* object)
{
	return object->mAttr.mObjData != NULL ? object->mAttr.mObjData->mShadowSize : 0;
}

static inline XObjSource* Source(const AttrInfo& attr)
{
	return attr.mObjData ? attr.mObjData->mSource : NULL;
}

// Wii retail tests the object data and its source again for each value it reads (fn_800AD498 at 0x800AD4AC)
static inline const char* ModelName(const AttrInfo& attr)
{
	return attr.mObjData && attr.mObjData->mSource ? attr.mObjData->mSource->mName : NULL;
}

static inline void StepColor(f32& current, f32& target, f32& speed, u32 frames)
{
	if (current != target) {
		current += speed * frames;
		if (speed > 0.0f && current >= target) {
			current = target;
			speed   = 0.0f;
		}
		if (speed < 0.0f && current <= target) {
			current = target;
			speed   = 0.0f;
		}
	}
}

// 0x800AC07C
void XObj::InitializeObject()
{
	Init();
	mStatus.mFlags    = 0;
	mCoord.mPlacement = NULL;
	mAttr.mObjData    = NULL;
	mAttr.mPlacement  = NULL;
	mFloors           = NULL;
	mPoolIndex        = 0;
	ResetObjectState();
	InitializeEventScriptContext(&mEvt, gGame.GetMsg(1), this);
	ClearAnimQueue();
}

// 0x800AC11C
void XObj::ResetObjectState()
{
	mEventScript        = NULL;
	mFloorHit.mTriangle = -1;
	mFloorHit.mTrigon   = 0;
	mFloorHit.mHeight   = 0.0f;
	mVec714.x           = 0.0f;
	mVec714.y           = 0.0f;
	mVec714.z           = 0.0f;
	ClearAnimQueue();
	mLastPos           = mMoveTranslate;
	mLastRot           = mMoveRotate;
	mLastAnimFrame     = -1.0f;
	mAnmQueue.mAnchorX = mAnmQueue.mAnchorZ = NAN;
	mAnmQueue.mMarkerOverride               = 0x80000000;
	mAnmQueue.mColorStep[0].mValue.x = mAnmQueue.mColorStep[0].mValue.y = mAnmQueue.mColorStep[0].mValue.z = 255.0f;
	mAnmQueue.mColorStep[0].mTarget.x = mAnmQueue.mColorStep[0].mTarget.y = mAnmQueue.mColorStep[0].mTarget.z = 255.0f;
	mAnmQueue.mColorStep[0].mSpeed.x = mAnmQueue.mColorStep[0].mSpeed.y = mAnmQueue.mColorStep[0].mSpeed.z = 0.0f;
	mAnmQueue.mColorStep[1].mValue.x = mAnmQueue.mColorStep[1].mValue.y = mAnmQueue.mColorStep[1].mValue.z = 0.0f;
	mAnmQueue.mColorStep[1].mTarget.x = mAnmQueue.mColorStep[1].mTarget.y = mAnmQueue.mColorStep[1].mTarget.z = 0.0f;
	mAnmQueue.mColorStep[1].mSpeed.x = mAnmQueue.mColorStep[1].mSpeed.y = mAnmQueue.mColorStep[1].mSpeed.z = 0.0f;
	ClearBaseMtx();
	_99C = 0;
}

// 0x800AC238, the placement read: copies the stage entry's transform, flags and parameters
// into the object, starts its animation, wires the event script and records its scope
// NONMATCHING: retail computes the empty floor list test and the screen bounds flag as values before it uses them, tests
// kinds 0x27E/0x345 as a switch and pools 9 to 0x13 with one subtraction, and stores some fields in another order.
BOOL XObj::LoadFromPlacement(const CoordInfo& info)
{
	BOOL ready = FALSE;
	if ((u64)info.mPlacement->mFlags & 0x80000000ULL) { // the placement opts out of loading
		return TRUE;
	}
	if ((mStatus.mFlags & 1) == 1) {
		ready = TRUE;
	} else {
		if (mAttr.mObjData == NULL) {
			mCoord.mPlacement = info.mPlacement;
			mAttr.Init((CoordInfo*)&info);
		}
		if (mFloors == NULL) {
			mFloors        = GetObjectCollisionList(info.mPlacement->mObjectId);
			mFloorMasks[0] = mFloorMasks[1] = 0;
			if (mFloors != NULL && mFloors->mId == -1) { // a -1 id means no floor list
				mFloors = NULL;
			}
		}
		if (!ModelName(mAttr)) {
			ready = TRUE;
		} else if (Source(mAttr)) {
			ready = fn_800AD498(this);
		}
	}
	if (ready) {
		mStatus.mFlags &= 0x0040000000000000ULL;
		mStatus.mFlags |= (mAttr.mObjData != NULL ? mAttr.mObjData->mFlags : 0) | (1ULL | ((u64)info.mPlacement->mFlags << 16));
		Vec pos = PlacementPosition(info);
		SetPos(pos);
		if (mStatus.mFlags & 0x800ULL) {
			SetTranslateX(GetPos()->x * gScreenWidthScale);
		}
		Vec rot = PlacementRotation(info);
		SetRot(rot);
		Vec scale = PlacementScale(info);
		SetScale(scale);
		mMoveSpeed0.Set(0.0f, 0.0f, 0.0f);
		mMoveSpeed1.Set(0.0f, 0.0f, 0.0f);
		if (mObject.m_pScnMdl != NULL) {
			SetAnim(mCoord.mPlacement->mStartAnim, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			s32 frames = (s32)GetAnimEndFrame();
			if (frames > 1) {
				SetAnim(GetAnimId(), TRUE, (f32)(rand() % frames), 1.0f, 1.0f, 15.0f);
			}
		}
		ResetObjectState();
		mColor1.Set(0xFF, 0xFF, 0xFF, 0);
		mColorsChanged = TRUE;
		mColor0.Set(0, 0, 0, 0);
		mColorsChanged = TRUE;
		if (mStatus.mFlags & 0x2ULL) {
			fn_800AF51C(this);
		}
		s32 index = GetStagePlacementIndex(mCoord.mPlacement);
		if (index >= 0) {
			mEventScript = GetStageScriptByIndex(index);
		} else {
			mEventScript = NULL;
		}
		if (mFloors != NULL) {
			mStatus.mFlags |= 0x0200000000000000ULL;
		} else {
			// both retails clear the bit again (GGTE01 0x800924E8, R24J01 0x800AC7DC); the GameCube source drops the else
			mStatus.mFlags &= ~0x0200000000000000ULL;
		}
		mPlacementParam0 = mCoord.mPlacement->mParam0;
		mPlacementParam1 = mCoord.mPlacement->mParam1;
		if (mStatus.mFlags & 0x800000ULL) {
			if (!(mStatus.mFlags & 0x100000000ULL)) {
				mStatus.mFlags &= ~0x800000ULL;
			}
		} else {
			s32 kind = GetKind();
			if (kind == 0x345 || kind == 0x27E) {
				mStatus.mFlags |= 0x800000ULL;
			}
		}
		if (HasModel()) {
			u32 flags[5];
			flags[0] = mStatus.mFlags & 0x800000ULL;
			flags[1] = mStatus.mFlags & 0x200000ULL;
			flags[2] = mStatus.mFlags & 0x40ULL;
			flags[3] = mStatus.mFlags & 0x20000ULL;
			flags[4] = mStatus.mFlags & 0x400000ULL;
			ApplyMaterialPresets(flags);
			if ((mStatus.mFlags & 0x1000000ULL) && IsStageDataLoaded() != 0) {
				vf1A8((f32)GetEnvData()[9] / 100.0f); // env slot 9 is the light level in percent
			}
		}
		UpdateObjectFloorHeights(this);
		UpdateObjectFloorXZExtent(this);
		if (fpclassify(mFloorXZExtent[0]) != FP_NAN && mFloorXZExtent[0] < 40.0f || (mStatus.mFlags & 0x400ULL)) {
			s32 cat = GetCategory();
			if (cat == 7 || cat == 8 || (u16)(cat - 0x14) <= 2) {
				mStatus.mFlags |= 0x80000000ULL;
			}
		}
		if (mStatus.mFlags & 0x2000ULL) { // flag 0x2000 overrides the small-extent flag
			mStatus.mFlags &= ~0x80000000ULL;
		}
		if (mStatus.mFlags & 0x8100000000ULL) { // either high bit maps to flag 0x4000
			mStatus.mFlags |= 0x4000ULL;
		}
		mSelectedFloorHeight = NAN;
		mSelectedFloorIndex  = 0;
		_188 = GetPool() == 2 || GetPool() == 9 || GetPool() == 5 || GetPool() == 0xA || GetPool() == 0xB || GetPool() == 0xC
		    || GetPool() == 0xD || GetPool() == 0xE || GetPool() == 0xF || GetPool() == 0x10 || GetPool() == 0x11 || GetPool() == 0x12
		    || GetPool() == 0x13;
		switch (GetKind()) {
		case 0x0:
			_18C = 0;
			break;
		case 0x6B:
		case 0x3B1:
		case 0x472:
			_18C = 1;
			break;
		case 0xF:
			_18C = 2;
			break;
		case 0xC4:
		case 0x24D:
			_18C = 3;
			break;
		case 0x113:
		case 0x24B:
			_18C = 4;
			break;
		case 0x159:
		case 0x42C:
			_18C = 5;
			break;
		case 0x117:
			_18C = 6;
			break;
		case 0xF8:
			_18C = 7;
			break;
		case 0xF7:
			_18C = 8;
			break;
		case 0x110:
			_18C = 9;
			break;
		case 0xD7:
		case 0x24C:
			_18C = 0xA;
			break;
		case 0x25E:
		case 0x345:
		case 0x459:
			_18C = 0xB;
			break;
		case 0x1D3:
		case 0x38E:
			_18C = 0xC;
			break;
		case 0x1FB:
		case 0x464:
			_18C = 0xD;
			break;
		case 0x26D:
			_18C = 0xE;
			break;
		case 0x1FC:
			_18C = 0xF;
			break;
		case 0xE:
			_18C = 0x10;
			break;
		case 0x6F:
			_18C = 0x11;
			break;
		case 0x26C:
		case 0x485:
			_18C = 0x12;
			break;
		case 0x317:
			_18C = 0x13;
			break;
		case 0x134:
			_18C = 0x14;
			break;
		case 0x10F:
		case 0x376:
			_18C = 0x15;
			break;
		case 0x156:
			_18C = 0x16;
			break;
		case 0x148:
			_18C = 0x17;
			break;
		case 0x2C5:
			_18C = 0x18;
			break;
		case 0x1D2:
			_18C = 0x19;
			break;
		case 0x2C3:
			_18C = 0x1A;
			break;
		case 0x29F:
		case 0x446:
		case 0x465:
			_18C = 0x1B;
			break;
		case 0x429:
		case 0x447:
		case 0x466:
			_18C = 0x1C;
			break;
		default:
			_18C = -1;
			break;
		}
		s32 cat            = GetPool();
		mScreenBoundsValid = cat == 2 || cat == 7 || (cat == 8 && (mStatus.mFlags & 0x100000000ULL)) || ((u16)cat >= 9 && (u16)cat <= 0x13)
		                  || _18C >= 0 || GetKind() == 0xE || GetKind() == 0x3AE || GetKind() == 0x1D0 || GetKind() == 0x260
		                  || GetKind() == 0x24E || GetKind() == 0x23F || GetKind() == 0x23D || GetKind() == 0x41D || GetKind() == 0x2A0
		                  || GetKind() == 0x30D || GetKind() == 0x30E || GetKind() == 0x46F || GetKind() == 0x34B || GetKind() == 0x324
		                  || GetKind() == 0x2C9 || (GetKind() == 0x6A && mPlacementParam0 == 1);
		_6DC       = 0;
		_6D8       = 0;
		mScreenTop = mScreenBottom = mScreenLeft = mScreenRight = NAN;
		if (mScreenBoundsValid) {
			mStatus.mFlags |= 0x100ULL;
		}
		fn_800B4988(this);
		AssignAnimEventCallback();
		mReleaseCountdown = 0;
		_9A4              = 0;
	}
	return mStatus.mFlags & 1;
}

// 0x800AD498, the load half of LoadFromPlacement: the kind's archive, model id and a tex-stage
// count out of the object data, "<name>.brres" through CObj::Load. the GameCube keeps this
// inline in xobjinit.cpp (there with "%s.dat" and ARAM flags instead of the stage count)
extern "C" BOOL fn_800AD498(XObj* obj)
{
	AttrInfo& attr     = obj->mAttr;
	ResourceFile* file = Source(attr) ? attr.mObjData->mSource->mArchive : NULL;
	const char* name   = ModelName(attr);
	u32 model          = attr.mObjData ? attr.mObjData->mModel : 0;
	u32 flags          = 0;
	if ((u64)(attr.mObjData ? attr.mObjData->mFlags : 0) & 0x80) { // obj flag 0x80 becomes load flag 0x10000
		flags |= 0x10000;
	}
	BOOL isWall2 = FALSE;
	if (ModelName(attr) != NULL && strcmp(ModelName(attr), "ufo/wall2") == 0) {
		isWall2 = TRUE;
	}
	if (isWall2) {
		flags |= 0x40000;
	}
	u64 objFlags = ((u64)obj->mCoord.mPlacement->mFlags << 16) | (attr.mObjData ? attr.mObjData->mFlags : 0);
	u32 texNum   = 3;
	if (objFlags & 4) {
		texNum = 4;
	}
	if (gGame.GetStatusFlags(0x2000000000ULL) != 0) {
		s32 cat;
		if ((objFlags & 0x20000000ULL) || obj->GetCategory() == 2 || ((cat = obj->GetCategory()) >= 4 && cat <= 16) != FALSE) {
			texNum += 1;
		}
	}
	if (gGame.GetStatusFlags(0x100000000000ULL) != 0) {
		s32 cat;
		if ((objFlags & 0x200000000000ULL) || obj->GetCategory() == 2 || ((cat = obj->GetCategory()) >= 4 && cat <= 16) != FALSE) {
			texNum += 5;
		}
	}
	if (obj->mStatus.mFlags & 0x200) {
		texNum += 1;
	}
	switch (obj->mCoord.mPlacement->mObjectId) {
	case 0xEE:
		texNum += 10;
		break;
	case 0x12A:
		texNum += 200;
		break;
	case 0x13C:
		texNum += 16;
		break;
	case 0x1BC:
		texNum += 12;
		break;
	}
	flags = (flags & 0xFFFFFF00) | texNum;
	char path[64];
	sprintf(path, "%s.brres", name);
	CFile entry;
	if (entry.ConvertPathToEntrynum(path) < 0) {
		strcpy(path, "test/unitCube.brres");
	}
	if (obj->Load(file, path, model, flags, 0, 0)) {
		return TRUE;
	}
	return FALSE;
}

// 0x800AD870, flags[0] asks for dst alpha 8, flags[1] or nothing for 4, on every material's pix copy
void XObj::ApplyMaterialPresets(const u32* flags)
{
	for (u32 i = 0; i < mObject.m_resMdl.GetResMatNumEntries(); i++) {
		ResMat mat = mObject.m_resMdl.GetResMat(i);
		ScnMdl::CopiedMatAccess access(mObject.m_pScnMdl, i);
		ResMatPix pix;
		pix = access.GetResMatPix(false);
		if (!pix.IsValid()) {
			pix = mat.GetResMatPix();
		}
		if (flags[0] != 0) {
			pix.GXSetDstAlpha(GX_TRUE, 8);
		} else if (flags[1] != 0) {
			pix.GXSetDstAlpha(GX_TRUE, 4);
		} else {
			pix.GXSetDstAlpha(GX_TRUE, 4);
		}
		pix.DCStore(false);
		mat.DCStore(false);
	}
}

// 0x800AD9D0
void XObj::SetDestinationAlpha(BOOL enabled, u8 value)
{
}

// 0x800AD9D4
void XObj::vf1A8(f32)
{
}

// 0x800AD9D8
void XObj::SetDiffuseColor(GXColor color)
{
	for (u32 i = 0; i < mObject.m_resMdl.GetResMatNumEntries(); i++) {
		ResMat mat = mObject.m_resMdl.GetResMat(i);
		ScnMdl::CopiedMatAccess access(mObject.m_pScnMdl, i);
		ResMatTevColor tevColor;
		tevColor = access.GetResMatTevColor(false);
		if (!tevColor.IsValid()) {
			tevColor = mat.GetResMatTevColor();
		}
		tevColor.GXSetTevKColor(GX_KCOLOR0, color);
		tevColor.DCStore(false);
		mat.DCStore(false);
	}
}

// 0x800ADB20
void XObj::Release()
{
	if (mArchive.mAnm.IsLoaded()) {
		if (GetAnimId() >= 0) {
			XObjSource* source = mAttr.mObjData != NULL ? mAttr.mObjData->mSource : NULL;
			if (source != NULL && source->mAnimNames != NULL) {
				if (!mObject.m_resFile.GetResAnmChr(source->mAnimNames[GetAnimId()]).IsValid()) {
					SetAnim(0, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				}
			}
			SetAnim(GetAnimId(), TRUE, GetAnimFrame(), 1.0f, 1.0f, 15.0f);
		}
		ClearAnmSource();
		if (mArchive.mAnm.mFile.IsLoaded()) {
			mArchive.mAnm.Release(TRUE);
			mArchive.mAnm.mFile.Close();
		}
	}
	if (mEvt.mData.mScript != NULL) {
		ResetEventScriptState(&mEvt, FALSE, FALSE, FALSE, FALSE);
	}
	if (mStatus.mFlags & 1) {
		CObj::Release();
	}
	mAttr.mObjData   = NULL;
	mAttr.mPlacement = NULL;
	mFloors          = NULL;
	mStatus.mFlags &= ~0x10001ULL;
}

// 0x800ADD28
void XObj::UpdateObject(u32 frames)
{
	if (mObject.m_pScnMdl != NULL) {
		if (mReleaseCountdown > 0 && !(mStatus.mFlags & 0x10000ULL)) {
			if (--mReleaseCountdown == 0) {
				Release();
			}
			return;
		}
		vf168(frames);
		if (mStatus.mFlags & 0x1000000000000000ULL) { // toppling: sink onto the floor hit
			if (mMoveTranslate.y + mVec714.y > mFloorHit.mHeight) {
				mMoveTarget0.y = mFloorHit.mHeight;
				f32 speed      = 0.15f + mMoveSpeed0.y; // fall faster, capped at 10
				if (speed > 10.0f) {
					speed = 10.0f;
				}
				mMoveSpeed0.y = speed;
			} else { // landed: take over the offset and stand straight
				mMoveSpeed0.y = 0.0f;
				mMoveTranslate.x += mVec714.x;
				mMoveTranslate.z += mVec714.z;
				mMoveTranslate.y = mFloorHit.mHeight;
				mVec714.x        = 0.0f;
				mVec714.y        = 0.0f;
				mVec714.z        = 0.0f;
				SetRotationX(0.0f);
				SetRotationZ(0.0f);
				mStatus.mFlags &= ~0x1000000000000000ULL;
				if (GetCategory() == 0x15) {
					mStatus.mFlags |= 0x2000000000000000ULL;
				} else if (GetCategory() == 0x16 && (mStatus.mFlags & 0x04000000ULL)) {
					mStatus.mFlags |= 0x2000000000000000ULL;
				}
			}
		}
		// move, scale and turn toward their targets, then animate
		((CObjVec*)&mMoveRotate)->Step((f32)frames);
		((CObjVec*)&mMoveTranslate)->Step((f32)frames);
		if (((CObjVec*)&mMoveScale)->Step((f32)frames)) {
			UpdateObjectFloorHeights(this);
			UpdateObjectFloorXZExtent(this);
		}
		if (mStatus.mFlags & 0x80000000000000ULL) { // the archive anm source's read is still running
			UpdateArchiveAnmSource(this);
		}
		UpdateAnim((f32)frames);
	}
	if ((mStatus.mFlags & 0x0010000000000000ULL) || mMoveTranslate.y != mLastPos.y) { // floor heights track the height
		UpdateObjectFloorHeights(this);
	}
	if (mEvt.mData.mScript != NULL) {
		CEvt_Update(&mEvt, frames);
	}
	if (mAnimEventCallback != NULL && !(mStatus.mFlags & 0x800ULL)) {
		f32 prev = mLastAnimFrame;
		mAnimEventCallback(this, GetAnimId(), prev, GetAnimFrame());
	}
	if (PSVECMag(&mMoveScale) > 0.0f) {
		gGame.mDrawLists[1].mRefs[gGame.mDrawLists[1].mCount].mObj   = this;
		gGame.mDrawLists[1].mRefs[gGame.mDrawLists[1].mCount].mIndex = 0;
		gGame.mDrawLists[1].mCount++;
	}
}

// 0x800AE170, steps the two queued material colors to their targets and flags the change
void XObj::vf168(u32 frames)
{
	if (mObject.m_pScnMdl != NULL) {
		for (s32 i = 0; i < 2; i++) {
			StepColor(mAnmQueue.mColorStep[i].mValue.x, mAnmQueue.mColorStep[i].mTarget.x, mAnmQueue.mColorStep[i].mSpeed.x, frames);
			StepColor(mAnmQueue.mColorStep[i].mValue.y, mAnmQueue.mColorStep[i].mTarget.y, mAnmQueue.mColorStep[i].mSpeed.y, frames);
			StepColor(mAnmQueue.mColorStep[i].mValue.z, mAnmQueue.mColorStep[i].mTarget.z, mAnmQueue.mColorStep[i].mSpeed.z, frames);
		}
		mColor1.Set(((u32)mAnmQueue.mColorStep[0].mValue.x << 24) | ((u32)mAnmQueue.mColorStep[0].mValue.y << 16)
		            | ((u32)mAnmQueue.mColorStep[0].mValue.z << 8));
		mColorsChanged = TRUE;
		mColor0.Set(((u32)mAnmQueue.mColorStep[1].mValue.x << 24) | ((u32)mAnmQueue.mColorStep[1].mValue.y << 16)
		            | ((u32)mAnmQueue.mColorStep[1].mValue.z << 8));
		mColorsChanged = TRUE;
	}
}

// 0x800AE448, queues the model on the scene's draw list when it has one and a nonzero scale
void XObj::vf170(Mtx view)
{
	if (mObject.m_pScnMdl == NULL) {
		return;
	}
	if (PSVECMag(&mMoveScale) > 0.0f) {
		gGame.mGs.mScene.mHead->PushBack(mObject.m_pScnMdl);
	}
}

// 0x800AE4B4
void XObj::DrawWithView(Mtx view)
{
	if (mObject.m_pScnMdl == NULL) {
		return;
	}
	if (mStatus.mFlags & 0x800) {
		return;
	}
	vf170(view);
}

// 0x800AE4E0
void XObj::DrawGroundShadow(f32 opacity)
{
	if (opacity == 0.0f) {
		return;
	}
	if (mObject.m_pScnMdl == NULL) {
		return;
	}
	if (mStatus.mFlags & 0x800) {
		return;
	}
	if (mStatus.mFlags & 0x4) {
		vf170(NULL);
	} else {
		DrawGroundShadowAt(&mMoveTranslate, 1.0f);
	}
}

// NONMATCHING: retail loads mObjData twice (r6, then r7) where our build keeps the first
// load live, and schedules the copy of the origin around it.
// 0x800AE53C, the blob shadow at a given spot: the model's scale times the kind's shadow
// size and a fixed 0.6 sets the blob, 170*opacity its alpha; the draw call takes both
// vectors by value, so the caller keeps its own copies
void XObj::DrawGroundShadowAt(const Vec* origin, f32 opacity)
{
	if (!(mStatus.mFlags & 0x8)) {
		return;
	}
	if (ShadowSize(this) == 0) {
		return;
	}
	Vec pos   = *origin;
	Vec scale = mMoveScale * (f32)ShadowSize(this) * 0.6f;
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gCustomShadow.Draw(pos, scale, (u32)(170.0f * opacity));
}

// 0x800AE6A8
void XObj::DrawCollisionShapes()
{
}

// 0x800AE6AC, the screen-list twin of vf170, gated on both flag bits being set
void XObj::DrawScreenOverlay()
{
	if (mObject.m_pScnMdl == NULL) {
		return;
	}
	if ((mStatus.mFlags & 0x10001) != 0x10001) {
		return;
	}
	if (!(mStatus.mFlags & 0x800)) {
		return;
	}
	gGame.mGs.mScene.mHead->PushBack(mObject.m_pScnMdl);
}

// NONMATCHING: same instruction stream (188 each side); retail schedules the flag test's
// lwz/and/xor. between the callee saves and the zero-stores between the render-state setup,
// here both run after. Register assignment differs with it.
// 0x800AE700, frames the object's on-screen bounds a margin wider while it is pointer-hovered
void XObj::vf198(f32 margin, f32 alpha, u32 color)
{
	if ((mStatus.mFlags & 0x10001) != 0x10001) {
		return;
	}
	if (mStatus.mFlags & 0x1000000000800) {
		return;
	}
	BOOL onScreen = mScreenBoundsValid && fpclassify(mScreenLeft) != FP_NAN && fpclassify(mScreenTop) != FP_NAN
	             && fpclassify(mScreenRight) != FP_NAN && fpclassify(mScreenBottom) != FP_NAN && mScreenLeft <= gScreenRight
	             && mScreenTop <= gScreenBottom && mScreenRight >= gScreenLeft && mScreenBottom >= gScreenTop;
	if (onScreen && _6D8 != 0) {
		SetGsChannelEnabled(&gGame.mGs, 0, 0);
		gGame.mGs.mCurRenderState->SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
		f32 l      = mScreenLeft - margin;
		f32 r      = mScreenRight + margin;
		f32 t      = mScreenTop - margin;
		f32 b      = mScreenBottom + margin;
		Vec pos[5] = { { l, t, 0.0f },   // top left
			           { r, t, 0.0f },   // top right
			           { r, b, 0.0f },   // bottom right
			           { l, b, 0.0f },   // bottom left
			           { l, t, 0.0f } }; // back to top left
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gGame.mGs.mCurRenderState->SetLineWidth(0xC, GX_TO_ONE);
		DrawGsLineStrip(&gGame.mGs, pos, (color & 0xFFFFFF00) | (u8)((color & 0xFF) * alpha), 5);
	}
}

// 0x800AE9F0, a second on-screen-bounds effect: a rotating two-tone ring (colored inner
// edge fading to a transparent rim, then a white copy under a different blend) around the
// object's screen box while it is hovered
// NONMATCHING: the instruction stream is structurally identical (same guards, same
// (h-w)*0.5f ring radii, same matrix chain, same two blend passes over 130 verts) -- the
// residue is register allocation (f23-f31/r25-r31 shift), MWCC picking pointer-walk
// stores instead of the retail base+index stfsux/stwux forms in the unrolled pass-2
// loop, and scheduling interleave around the u64 cvt scratch pairs
extern "C" void fn_800AE9F0(XObj* obj, f32 margin, f32 scale, f32 rot, u32 color)
{
	if ((obj->mStatus.mFlags & 0x10001) != 0x10001) {
		return;
	}
	if (obj->mStatus.mFlags & 0x800) {
		return;
	}
	SetGsChannelEnabled(&gGame.mGs, 0, 0);
	gGame.mGs.mCurRenderState->SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
	Vec out[130];
	Vec vtx[130];
	u32 colors[130];
	Mtx transM, scaleM, rotM, mtx;
	u32 edge1 = color & 0xFFFFFF00;
	edge1 |= (u8)(0.8f * ((color & 0xFF) * scale));
	u32 edge0 = edge1 & 0xFFFFFF00;
	f32 l     = obj->mScreenLeft - margin;
	f32 r     = obj->mScreenRight + margin;
	f32 t     = obj->mScreenTop - margin;
	f32 b     = obj->mScreenBottom + margin;
	f32 w     = r - l;
	f32 h     = b - t;
	f32 cx    = w * 0.5f + l;
	f32 cy    = h * 0.5f + t;
	f32 rIn   = (h - w) * 0.5f - 2.0f;
	f32 rOut  = (h - w) * 0.5f + 6.0f + 4.0f * scale;
	for (s32 i = 0; i < 65; i++) {
		s32 j         = i * 2;
		vtx[j].x      = rIn * std::cosf(i * (PI / 32.0f));
		vtx[j].y      = rIn * std::sinf(i * (PI / 32.0f));
		vtx[j].z      = 0.0f;
		colors[j]     = edge1;
		vtx[j + 1].x  = rOut * std::cosf(i * (PI / 32.0f));
		vtx[j + 1].y  = rOut * std::sinf(i * (PI / 32.0f));
		vtx[j + 1].z  = 0.0f;
		colors[j + 1] = edge0;
	}
	PSMTXTrans(transM, cx, cy, 0.0f);
	f32 size = 1.0f + (1.0f - scale);
	PSMTXScale(scaleM, size, size, size);
	PSMTXConcat(transM, scaleM, mtx);
	PSMTXRotRad(rotM, 'z', rot);
	PSMTXConcat(mtx, rotM, mtx);
	PSMTXMultVecArray(mtx, vtx, out, 130);
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	DrawGsColoredTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, out, colors, 0x26);
	DrawGsColoredTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, out + 42, colors, 0x26);
	DrawGsColoredTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, out + 86, colors, 0x26);
	for (s32 i = 0; i < 65; i++) {
		s32 j         = i * 2;
		colors[j]     = 0xFFFFFF00 | (u8)((edge1 & 0xFF) * scale);
		colors[j + 1] = 0xFFFFFF00;
	}
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
	DrawGsColoredTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, out, colors, 0x26);
	DrawGsColoredTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, out + 42, colors, 0x26);
	DrawGsColoredTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, out + 86, colors, 0x26);
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
}

// 0x800AF098, the READ command's start half: kicks the archive's animation-file read and
// arms the flag UpdateObject polls; the panic names the header the helper family lives in
extern "C" BOOL fn_800AF098(XObj* obj, const char* path)
{
	if (StartArchiveAnmRead(obj, path)) {
		obj->mStatus.mFlags |= 0x80000000000000ULL;
		return TRUE;
	}
	return FALSE;
}

// 0x800AF12C, the READ command's empty-path half: rebinds the playing anim to the object's
// own file (resetting to anim 0 when only the archive had it), then drops the source,
// releases the archive and closes the file
extern "C" void fn_800AF12C(XObj* obj)
{
	if (obj->mArchive.mAnm.IsLoaded()) {
		if (obj->GetAnimId() >= 0) {
			XObjSource* source = obj->mAttr.mObjData != NULL ? obj->mAttr.mObjData->mSource : NULL;
			if (source != NULL) {
				if (source->mAnimNames != NULL) {
					if (!obj->mObject.m_resFile.GetResAnmChr(source->mAnimNames[obj->GetAnimId()]).IsValid()) {
						obj->SetAnim(0, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
					}
				}
			}
			f32 frame = obj->GetAnimFrame();
			obj->SetAnim(obj->GetAnimId(), TRUE, frame, 1.0f, 1.0f, 15.0f);
		}
		obj->ClearAnmSource();
		if (obj->mArchive.mAnm.mFile.IsLoaded()) {
			obj->mArchive.mAnm.Release(TRUE);
			obj->mArchive.mAnm.mFile.Close();
		}
	}
}

// 0x800AF2C8, the kind's packed anim id: the low halfword names the character animation, the high
// one a material animation; both index the source's own name table, each wrapping at 1000
void XObj::SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate)
{
	if (id != GetAnimId()) {
		mLastAnimFrame = -1.0f;
	} else if (force && GetAnimFrame() != frame) {
		mLastAnimFrame = -1.0f;
	}
	if (mStatus.mFlags & 0x20000000000000ULL) {
		blend = 1.0f;
	}
	s32 animIndex      = (id & 0xFFFF) % 1000;
	XObjSource* source = Source(mAttr);
	if (source != NULL && source->mAnimNames != NULL) {
		if (animIndex >= source->mAnimCount) {
			animIndex = 0;
		}
		CObjAnim anim;
		anim.mName = source->mAnimNames[animIndex];
		anim.mId   = id;
		CObj::SetAnim(&anim, force, frame, rate, blend, blendRate);
		if ((id & ~0xFFFF) != 0) {
			s32 matIndex = (id >> 16) % 1000;
			if (matIndex < source->mAnimCount) {
				CObjAnim matAnim;
				matAnim.mName = source->mAnimNames[matIndex];
				matAnim.mId   = id;
				SetMatAnim(&matAnim, frame);
			}
		}
	} else {
		CObj::SetAnim(id, force, frame, rate, blend, blendRate);
	}
}

// 0x800AF4CC
void XObj::ClearAnim()
{
	CObj::ClearAnim();
	mStatus.mFlags &= ~0x0008000000000000ULL;
}

// the marker the material pass writes into ResTev's dummy bytes; retail's asserts here name
// xobj.cpp (the GameCube's obja.cpp)
#define UPDATED_TEV_MAGIC_NUMBER 0xC3
#define ADD_TEV_STAGES           1

// 0x800AF51C, the material pass LoadFromPlacement runs while the placement flag is set: every
// material gains a final TEV stage multiplying the previous colour by the rendered shadow
// texture, unless its "sdw" user-data item's first value is -1
extern "C" void fn_800AF51C(XObj* obj)
{
	if (obj->mObject.m_pScnMdl == NULL) {
		return;
	}
	u32 numMats = obj->mObject.m_resMdl.GetResMatNumEntries();
	for (u32 i = 0; i < numMats; i++) {
		ResMat mat = obj->mObject.m_resMdl.GetResMat(i);
		ScnMdl::CopiedMatAccess access(obj->mObject.m_pScnMdl, i);

		ResGenMode genMode;
		genMode = access.GetResGenMode(false);
		if (!genMode.IsValid()) {
			genMode = mat.GetResGenMode();
		}
		NW4RAssert_FileLine("xobj.cpp", 0x749, genMode.IsValid());
		ResMatTevColor tevColor;
		tevColor = access.GetResMatTevColor(false);
		if (!tevColor.IsValid()) {
			tevColor = mat.GetResMatTevColor();
		}
		NW4RAssert_FileLine("xobj.cpp", 0x74F, tevColor.IsValid());
		ResMatTexCoordGen texCoordGen;
		texCoordGen = access.GetResMatTexCoordGen(false);
		if (!texCoordGen.IsValid()) {
			texCoordGen = mat.GetResMatTexCoordGen();
		}
		NW4RAssert_FileLine("xobj.cpp", 0x755, texCoordGen.IsValid());
		ResTexObj texObj;
		texObj = access.GetResTexObj(false);
		if (!texObj.IsValid()) {
			texObj = mat.GetResTexObj();
		}
		NW4RAssert_FileLine("xobj.cpp", 0x75B, texObj.IsValid());
		ResTexSrt texSrt;
		texSrt = access.GetResTexSrt(false);
		if (!texSrt.IsValid()) {
			texSrt = mat.GetResTexSrt();
		}
		NW4RAssert_FileLine("xobj.cpp", 0x761, texSrt.IsValid());
		ResTev tev;
		tev = access.GetResTev(false);
		if (!tev.IsValid()) {
			tev = mat.GetResTev();
		}
		NW4RAssert_FileLine("xobj.cpp", 0x767, tev.IsValid());
		if (i == 0 && tev.ptr()->dummy[6] == UPDATED_TEV_MAGIC_NUMBER) {
			return;
		}

		ResUserData userData = mat.GetResUserData();
		if (userData.IsValid()) {
			ResUserDataItem item = userData.GetResUserDataItem("sdw");
			if (item.IsValid() && item.GetNumData() != 0 && item.GetS32(0) == -1) {
				continue;
			}
		}

		u32 numTex          = mat.GetNumResTexPlttInfo();
		u32 numTexGens      = genMode.GXGetNumTexGens();
		u32 numTevStages    = genMode.GXGetNumTevStages();
		u32 numTevStageData = tev.GetNumTevStages();
		if (numTex > 7) {
			OSReport("mat '%s' has more than %d textures.(%d)\n", mat.GetName(), 7, numTex);
			continue;
		}
		if (numTexGens > 7) {
			OSReport("mat '%s' has more than %d tex coord gens.(%d)\n", mat.GetName(), 7, numTexGens);
			continue;
		}
		if (numTevStages > 15) {
			OSReport("mat '%s' has more than %d tev stages.(%d)\n", mat.GetName(), 15, numTevStages);
			continue;
		}

		// the new tex gen is a position transform on its own Wii texmtx base (0x40 + 3*n)
		GXTexMapID sdwTexMapId = (GXTexMapID)numTex;
		u32 postMtx            = 0x40 + numTexGens * 3;
		GXColor color          = { 0x00, 0x00, 0x00, 0xFF };
		// the assertion text keeps the original's space after the '!'
		// clang-format off
		NW4RAssert_FileLine("xobj.cpp", 0x846, ! texObj.IsValidTexObj(sdwTexMapId));
		// clang-format on
		*texObj.GetTexObj(sdwTexMapId) = gGame.mShadow.mTex;
		texObj.Validate(sdwTexMapId);
		genMode.GXSetNumTevStages((u8)(numTevStages + ADD_TEV_STAGES));
		genMode.GXSetNumTexGens((u8)(numTexGens + 1));
		tevColor.GXSetTevKColor(GX_KCOLOR2, color);
		tevColor.DCStore(false);
		texCoordGen.GXSetTexCoordGen2((GXTexCoordID)numTexGens, GX_TG_MTX3x4, GX_TG_POS, GX_FALSE, postMtx);
		texCoordGen.DCStore(false);
		texSrt.SetEffectMtx(numTexGens, NULL);
		texSrt.SetMapMode(numTexGens, 2, 1, -1);
		texSrt.SetTexSrtFlag(numTexGens, 0xF);

		GXTevStageID stage = (GXTevStageID)numTevStages;
		if (tev.ptr()->dummy[6] == 0) {
			tev.SetNumTevStages((u8)(numTevStages + ADD_TEV_STAGES));
			tev.GXSetTevDirect(stage);
			tev.GXSetTevKColorSel(stage, GX_TEV_KCSEL_K2);
			tev.GXSetTevOrder(stage, (GXTexCoordID)numTexGens, sdwTexMapId, GX_COLOR_NULL);
			tev.GXSetTevColorIn(stage, GX_CC_CPREV, GX_CC_KONST, GX_CC_TEXA, GX_CC_ZERO);
			tev.GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
			tev.GXSetTevAlphaIn(stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
			tev.GXSetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
			tev.ptr()->dummy[6] = UPDATED_TEV_MAGIC_NUMBER;
			tev.DCStore(false);
			NW4RAssert_FileLine("xobj.cpp", 0x89C, numTevStages == numTevStageData);
		} else {
			NW4RAssert_FileLine("xobj.cpp", 0x89E, numTevStages + ADD_TEV_STAGES == numTevStageData);
		}
		NW4RAssert_FileLine("xobj.cpp", 0x8A0, tev.ptr()->dummy[6] == UPDATED_TEV_MAGIC_NUMBER);
	}
}

// 0x800AFF80
void XObj::vf1BC(s32 mode)
{
	if (mObject.m_pScnMdl == NULL) {
		return;
	}
	for (u32 i = 0; i < mObject.m_resMdl.GetResMatNumEntries(); i++) {
		ResMat mat = mObject.m_resMdl.GetResMat(i);
		ScnMdl::CopiedMatAccess access(mObject.m_pScnMdl, i);
		ResGenMode genMode;
		genMode = access.GetResGenMode(false);
		if (!genMode.IsValid()) {
			genMode = mat.GetResGenMode();
		}
		genMode.GXSetCullMode((GXCullMode)mode);
		mat.DCStore(false);
	}
}

// 0x800B008C, keeps each tev's old cull mode in the spare tag byte before forcing mode
void XObj::SetCullMode(s32 mode)
{
	if (mObject.m_pScnMdl == NULL) {
		return;
	}
	for (u32 i = 0; i < mObject.m_resMdl.GetResMatNumEntries(); i++) {
		ResMat mat = mObject.m_resMdl.GetResMat(i);
		ScnMdl::CopiedMatAccess access(mObject.m_pScnMdl, i);
		ResGenMode genMode;
		genMode = access.GetResGenMode(false);
		if (!genMode.IsValid()) {
			genMode = mat.GetResGenMode();
		}
		ResTev tev;
		tev = access.GetResTev(false);
		if (!tev.IsValid()) {
			tev = mat.GetResTev();
		}
		if (tev.ptr()->dummy[5] == 0) {
			tev.ptr()->dummy[5] = genMode.GXGetCullMode() + 1;
		}
		genMode.GXSetCullMode((GXCullMode)mode);
		mat.DCStore(false);
	}
}

// 0x800B0210
void XObj::ResetCullMode()
{
	if (mObject.m_pScnMdl == NULL) {
		return;
	}
	for (u32 i = 0; i < mObject.m_resMdl.GetResMatNumEntries(); i++) {
		ResMat mat = mObject.m_resMdl.GetResMat(i);
		ScnMdl::CopiedMatAccess access(mObject.m_pScnMdl, i);
		ResTev tev;
		tev = access.GetResTev(false);
		if (!tev.IsValid()) {
			tev = mat.GetResTev();
		}
		if (tev.ptr()->dummy[5] == 0) {
			continue;
		}
		ResGenMode genMode;
		genMode = access.GetResGenMode(false);
		if (!genMode.IsValid()) {
			genMode = mat.GetResGenMode();
		}
		genMode.GXSetCullMode((GXCullMode)(tev.ptr()->dummy[5] - 1));
		mat.DCStore(false);
	}
}

static inline void StoreFloorEdge(XObjEdge& edge, const Vec& origin, const Vec& a, const Vec& b)
{
	edge.mContactOffset.x -= origin.x;
	edge.mContactOffset.y -= origin.y;
	edge.mContactOffset.z -= origin.z;
	edge.mFrom.x = a.x - origin.x;
	edge.mFrom.y = a.y - origin.y;
	edge.mFrom.z = a.z - origin.z;
	edge.mTo.x   = b.x - origin.x;
	edge.mTo.y   = b.y - origin.y;
	edge.mTo.z   = b.z - origin.z;
}

static inline void StoreSweepContact(const Vec* from, const Vec* to, Vec* contact, Vec& dest, const Vec& hit, f32 top)
{
	if (to->y == top) {
		contact->x = to->x;
		// The original copies the destination height into Z on an exact top hit.
		contact->z = to->y;
		contact->y = from->y;
	} else {
		contact->x = hit.x;
		contact->z = hit.z;
		contact->y = from->y;
		dest.x     = hit.x;
		dest.z     = hit.z;
	}
}

// 0x800B034C
// NONMATCHING: retail hands OnPlayerContact the contact delta as an unnamed temporary (lowest stack slot) and calls
// PSVECMag between building it and the call, as if the virtual took (const Vec&, f32, s32); it takes
// (const CVec&, s32) as on the GameCube
u32 XObj::TestFloorCollision(const Vec* from, const Vec* to, f32 radius, f32 height, Vec* push, Vec* contact, s32* cursor, s32 flags)
{
	if (!(mStatus.mFlags & 0x0200000000000000ULL)) {
		if (cursor)
			*cursor = -1;
		return 0;
	}
	if (mStatus.mFlags & 0x0C00000000000000ULL) {
		if (cursor)
			*cursor = -1;
		return 0;
	}
	if (mStatus.mFlags & 0x4000000000000000ULL) {
		if (cursor)
			*cursor = -1;
		return 0;
	}
	u32 result = 0;
	CVec start(*(const CVec*)from); // the callers pass CVecs
	start.y = 0;
	CVec dest(*(const CVec*)to);
	dest.y = 0;
	CVec hit;
	s32 i = cursor ? *cursor : 0; // a cursor lets a caller resume after a hit
	for (; mFloors[i].mId != -1; ++i) {
		if (!(mFloors[i].mFlags & 1)) // the Wii skips floors this flag clears
			continue;
		u32 collision = 0;
		Vec center    = mMoveScale * (mVec714 + GetFloorCenterOffset(&mFloors, i));
		Vec extent    = mMoveScale * GetFloorExtent(&mFloors, i);
		f32 objYaw    = mMoveRotate.y;
		f32 angle     = DEG2RAD * mFloors[i].mYawDegrees;
		f32 yaw       = objYaw + angle;
		switch (mFloors[i].mId) {
		case 0:
		case 1: { // a disc
			CVec middle(0, 0, 0);
			Mtx world, local, rotate, scale, transform;
			PSMTXTrans(world, mMoveTranslate.x, mMoveTranslate.y, mMoveTranslate.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', yaw);
			PSMTXConcat(world, rotate, transform);
			PSMTXConcat(transform, local, transform);
			PSMTXConcat(transform, scale, transform);
			PSMTXMultVec(transform, &middle, &middle);
			const f32 y = middle.y;
			middle.y    = 0;
			f32 reach   = radius + extent.x;
			if (PSVECDistance(&middle, &dest) < reach) { // inside the disc's radius
				CVec travel              = (dest - start).Normalize();
				CVec normal              = (dest - middle).Normalize();
				CVec reflect             = ReflectVectorAboutNormal(&travel, &normal);
				*push                    = reflect * (dest - start).Length() * 0.0f;
				hit                      = middle + normal * reach;
				mEdges[i].mContactOffset = (middle + normal * extent.x) - mMoveTranslate;
				if (to->y <= mFloorHeights[i] && to->y >= ((y - extent.y) - height)) {
					StoreSweepContact(from, to, contact, dest, hit, mFloorHeights[i]);
					collision = 3; // touching it within its height span
				} else if (to->y < ((y - extent.y) - height)) {
					collision = 0;
				} else {
					collision = 1; // above it
				}
			}
			break;
		}
		case 2: { // a box
			Mtx base, local, rotate, scale, transform;
			PSMTXTrans(base, mMoveTranslate.x, mMoveTranslate.y, mMoveTranslate.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', yaw);
			PSMTXConcat(base, rotate, transform);
			PSMTXConcat(transform, local, transform);
			PSMTXConcat(transform, scale, transform);
			f32 h = (2.0f / (3.0f * nw4r::math::FrSqrt(3.0f))) * 0.5f;
			static Vec corners[8]
			    = { { -h, h, -h }, { h, h, -h }, { h, h, -h }, { h, h, h }, { h, h, h }, { -h, h, h }, { -h, h, h }, { -h, h, -h } };
			Vec world[8];
			PSMTXMultVecArray(transform, corners, world, 8);
			for (s32 side = 0; side < 4; ++side) {
				collision = ResolveCircleWallCollisionXZ(&start, &dest, &world[side * 2], &world[side * 2 + 1], &hit,
				                                         &mEdges[i].mContactOffset, push, 0, radius);
				if (collision) {
					collision = 8; // a wall hit
					StoreFloorEdge(mEdges[i], mMoveTranslate, world[side * 2], world[side * 2 + 1]);
					break;
				}
			}
			if (!collision && IsPointInsideQuadXZ(&dest, &world[0], &world[2], &world[4], &world[6])) {
				collision = 4; // inside it
				hit.x     = to->x;
				hit.z     = to->z;
			}
			if (collision) {
				if (to->y <= mFloorHeights[i] && to->y >= (world[0].y - 2.f * (extent.y * h) - height)) {
					StoreSweepContact(from, to, contact, dest, hit, mFloorHeights[i]);
					collision = 3;
				} else if (to->y < (world[0].y - 2.f * (extent.y * h) - height)) {
					collision = 0;
				} else {
					collision = 1; // above it
				}
			}
			break;
		}
		case 3: { // a wall segment
			Mtx base, local, rot, extra, scale, transform;
			PSMTXTrans(base, mMoveTranslate.x, mMoveTranslate.y, mMoveTranslate.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rot, 'y', objYaw);
			PSMTXRotRad(extra, 'y', angle);
			PSMTXConcat(base, rot, transform);
			PSMTXConcat(transform, local, transform);
			PSMTXConcat(transform, extra, transform);
			PSMTXConcat(transform, scale, transform);
			Vec wall[2];
			static Vec ends[2] = { { -.5f, 0, 0 }, { .5f, 0, 0 } };
			PSMTXMultVecArray(transform, ends, wall, 2);
			u32 touched
			    = ResolveCircleWallCollisionXZ(&start, &dest, &wall[0], &wall[1], contact, &mEdges[i].mContactOffset, push, 1, radius);
			if (touched) {
				collision  = 3; // the wall stops the sweep
				contact->y = from->y;
				StoreFloorEdge(mEdges[i], mMoveTranslate, wall[0], wall[1]);
			}
			break;
		}
		case 5: { // a quad from this and the next three records
			Mtx translate, rotate, scale, transform;
			Vec quad[4];
			for (s32 j = 0; j < 4; ++j)
				quad[j] = mVec714 + GetFloorCenterOffset(&mFloors, i + j);
			Vec size       = mMoveScale * GetFloorExtent(&mFloors, i);
			f32 floorAngle = DEG2RAD * mFloors[i].mYawDegrees;
			f32 rotY       = mMoveRotate.y + floorAngle;
			PSMTXTrans(translate, mMoveTranslate.x, mMoveTranslate.y, mMoveTranslate.z);
			PSMTXScale(scale, size.x, size.y, size.z);
			PSMTXRotRad(rotate, 'y', rotY);
			PSMTXConcat(translate, rotate, transform);
			PSMTXConcat(transform, scale, transform);
			PSMTXMultVecArray(transform, quad, quad, 4);
			for (s32 j = 0; j < 4; ++j) {
				collision = ResolveCircleWallCollisionXZ(&start, &dest, &quad[j], &quad[(j + 1) % 4], &hit, &mEdges[i + 3].mContactOffset,
				                                         push, 1, radius);
				if (collision) {
					collision = 8;
					StoreFloorEdge(mEdges[i + 3], mMoveTranslate, quad[j], quad[(j + 1) % 4]);
					break;
				}
			}
			if (!collision && IsPointInsideQuadXZ(&dest, &quad[0], &quad[1], &quad[2], &quad[3])) {
				collision = 4;
				hit.x     = to->x;
				hit.z     = to->z;
			}
			if (collision) {
				if (to->y <= mFloorHeights[i] && to->y >= (quad[0].y - extent.y / 2.f - height)) {
					StoreSweepContact(from, to, contact, dest, hit, mFloorHeights[i]);
					collision = 3;
				} else if (to->y < (quad[0].y - extent.y / 2.f - height)) {
					collision = 0;
				} else {
					collision = 1; // above it
				}
			}
			i += 3;
			break;
		}
		}
		if (collision) {
			mFloorMasks[0] |= 1u << i; // mark the floor touched
			result |= collision;
			mHitFloorIndex = i;
			if (cursor) {
				++i;
				break;
			}
		}
	}
	if (cursor) {
		*cursor = i;
		if (mFloors[i].mId == -1)
			*cursor = -1;
	}
	if (result) {
		mStatus.mFlags |= 0x0100000000000000ULL;
		if ((flags & 2) && (result & 3) == 3) { // any contact (3) can start its event script
			XObjChr* player = gGame.GetPlayer();
			if ((mStatus.mFlags & 0x20000000000ULL) && !(mStatus.mFlags & 0x8000000000000000ULL) && !gGame.GetStatusFlags(0x400)
			    && player->mAttachmentRequest < 0
			    && (!gGame.GetStatusFlags(0x40000000) || !IsPlayerStopped(player) || !player->mBatteryDrains
			        || (mStatus.mFlags & 0x8000))) {
				mStatus.mFlags |= 0x8000000000000000ULL;
				u8* script = (u8*)GetEventScript();
				StartOrQueueEventScript(&gGame.mEvt, script, this, -1, -1);
			}
		}
		if (flags & 1) { // let the object's own handler react and adjust the result
			const CVec& delta = *(CVec*)contact - *from;
			PSVECMag(push);
			result = OnPlayerContact(delta, result);
		}
	} else
		mStatus.mFlags &= ~0x0100000000000000ULL;
	return result;
}

// From 0x800B1558 to the end of the file: the object's collision floors, its screen projection virtuals and
// the event virtuals. The Wii source merges the GameCube's cjanim.cpp with the floor helpers obja.cpp and xobjfloor.cpp carried.
// NONMATCHING: retail expands the floor readers GetFloorCenterOffset, GetFloorExtent and GetFloorYawRadians and
// GetOutwardPerpendicularToEdge (xobj_chr.cpp), which the source calls. The per-frame animation stepper fn_800B4988,
// ExecCallback_CALC_MAT and XObj2D::ExecCallbackA differ besides; the last two only in register assignment.

extern "C" {
f64 fmax(f64 x, f64 y);
f64 fmin(f64 x, f64 y);
}
// set from the TV format in init.cpp (50 or 60)
extern s32 gRefreshRate;

// the file's one static registration: the shadow helper xobj_chr queries
// (retail bss 0x80456A5C, .ctors 0x802C45A8)
CustomShadow gCustomShadow;

static inline void TriggerObjectEvent(XObj* object, u32 first, u32 second)
{
	const void* script = object->GetEventScript();
	if (!IsPlayerBlockingEvents(gGame.GetPlayer())) {
		StartOrQueueEventScript(&gGame.mEvt, (u8*)script, object, first, second);
	}
}

static inline void MakeFloorTransform(const XObj* object, const Vec& center, const Vec& extent, f32 yaw, Mtx result)
{
	Mtx world, local, rotate, scale;
	PSMTXTrans(world, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
	PSMTXTrans(local, center.x, center.y, center.z);
	PSMTXScale(scale, extent.x, extent.y, extent.z);
	PSMTXRotRad(rotate, 'y', yaw);
	PSMTXConcat(world, rotate, result);
	PSMTXConcat(result, local, result);
	PSMTXConcat(result, scale, result);
}

// NONMATCHING: retail builds the result in a stack CVec and copies it to the sret slot;
// the Wii unit's build applies NRVO into the sret object (same source as the GameCube unit)
// CVec::operator* per component
CVec CVec::operator*(Vec other) const
{
	CVec result = *this;
	result.x *= other.x;
	result.y *= other.y;
	result.z *= other.z;
	return result;
}

extern "C" CVec ReflectVectorAboutNormal(const Vec* source, const Vec* normal)
{
	CVec result;
	C_VECReflect(source, normal, &result);
	return result;
}

static inline s32 IntersectFloorRay(const Vec& start, const Vec& end, const Vec& a, const Vec& b, CVec& hit, s32 segment)
{
	return IntersectLinesXZ(&start, &end, &a, &b, &hit, segment);
}

static inline void FloorNormalAngle(const CVec& normal, Vec* out, f32& angle)
{
	angle = WrapAngle(atan2(normal.x, normal.z));
	if (out)
		*out = normal;
}

extern "C" f32 GetFloorFacingAngle(XObj* object, const Vec* pos, s32 index, s32 requireSegment, Vec* contact, Vec* normalOut)
{
	CVec from(*pos);
	from.y = 0.0f;
	CVec middle;
	f32 angle = NAN;

	Vec center   = object->mMoveScale * (object->mVec714 + GetFloorCenterOffset(&object->mFloors, index));
	Vec extent   = object->mMoveScale * GetFloorExtent(&object->mFloors, index);
	f32 baseYaw  = object->mMoveRotate.y;
	f32 floorYaw = GetFloorYawRadians(&object->mFloors, index);
	f32 yaw      = baseYaw + floorYaw;
	switch (object->mFloors[index].mId) {
	case 0:
	case 1: { // a disc: face its center
		Mtx world, local, rotate, scale, transform;
		PSMTXTrans(world, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
		PSMTXTrans(local, center.x, center.y, center.z);
		PSMTXScale(scale, extent.x, extent.y, extent.z);
		PSMTXRotRad(rotate, 'y', yaw);
		PSMTXConcat(world, rotate, transform);
		PSMTXConcat(transform, local, transform);
		PSMTXConcat(transform, scale, transform);
		static Vec origin = { 0.0f, 0.0f, 0.0f };
		PSMTXMultVec(transform, &origin, &middle);
		middle.y = 0.0f;
		angle    = atan2(middle.x - from.x, middle.z - from.z);
		break;
	}
	case 2: { // a box: face the wall edge the ray crosses
		Mtx world, local, rotate, scale, transform;
		PSMTXTrans(world, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
		PSMTXTrans(local, center.x, center.y, center.z);
		PSMTXScale(scale, extent.x, extent.y, extent.z);
		PSMTXRotRad(rotate, 'y', yaw);
		PSMTXConcat(world, rotate, transform);
		PSMTXConcat(transform, local, transform);
		PSMTXConcat(transform, scale, transform);
		static Vec origin = { 0.0f, 0.0f, 0.0f };
		PSMTXMultVec(transform, &origin, &middle);
		middle.y = 0.0f;
		f32 h    = (2.0f / (3.0f * nw4r::math::FrSqrt(3.0f))) * 0.5f;
		static Vec corners[8]
		    = { { -h, h, -h }, { h, h, -h }, { h, h, -h }, { h, h, h }, { h, h, h }, { -h, h, h }, { -h, h, h }, { -h, h, -h } };
		Vec points[8];
		PSMTXMultVecArray(transform, corners, points, 8);
		for (s32 i = 0; i < 4; ++i) {
			Vec& a = points[2 * i];
			Vec& b = points[2 * i + 1];
			CVec hit, normal;
			if (IntersectLinesXZ(&from, &middle, &a, &b, &hit, 1)) {
				a.y = b.y = 0.0f;
				GetOutwardPerpendicularToEdge(&from, &a, &b, &normal);
				PSVECNormalize(&normal, &normal);
				if (contact && IntersectFloorRay(from - normal * 100.0f, from + normal * 100.0f, a, b, hit, 0))
					*contact = hit;
				if (requireSegment) {
					if (IntersectFloorRay(from - normal * 100.0f, from + normal * 100.0f, a, b, hit, 1)) {
						FloorNormalAngle(normal, normalOut, angle);
						break;
					}
				} else {
					FloorNormalAngle(normal, normalOut, angle);
					break;
				}
			}
		}
		break;
	}
	case 3:
		break;
	case 5: { // a quad: face the edge the ray crosses
		Mtx translate, rotate, scaling, transform;
		Vec corners[4];
		for (s32 j = 0; j < 4; ++j)
			corners[j] = object->mVec714 + GetFloorCenterOffset(&object->mFloors, index - 3 + j);
		Vec scale     = object->mMoveScale * GetFloorExtent(&object->mFloors, index);
		f32 baseAngle = object->mMoveRotate.y;
		f32 turnAngle = GetFloorYawRadians(&object->mFloors, index);
		f32 angleY    = baseAngle + turnAngle;
		PSMTXTrans(translate, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
		PSMTXScale(scaling, scale.x, scale.y, scale.z);
		PSMTXRotRad(rotate, 'y', angleY);
		PSMTXConcat(translate, rotate, transform);
		PSMTXConcat(transform, scaling, transform);
		PSMTXMultVecArray(transform, corners, corners, 4);
		IntersectLinesXZ(&corners[0], &corners[2], &corners[1], &corners[3], &middle, 1);
		for (s32 i = 0; i < 4; ++i) {
			Vec& a = corners[i];
			Vec& b = corners[(i + 1) % 4];
			CVec hit, normal;
			if (IntersectLinesXZ(&from, &middle, &a, &b, &hit, 1)) {
				if (contact)
					*contact = hit;
				a.y = b.y = 0.0f;
				GetOutwardPerpendicularToEdge((Vec*)pos, &a, &b, &normal);
				PSVECNormalize(&normal, &normal);
				if (contact && IntersectFloorRay(from - normal * 100.0f, from + normal * 100.0f, a, b, hit, 0))
					*contact = hit;
				if (requireSegment) {
					if (IntersectFloorRay(from - normal * 100.0f, from + normal * 100.0f, a, b, hit, 1)) {
						FloorNormalAngle(normal, normalOut, angle);
						break;
					}
				} else {
					FloorNormalAngle(normal, normalOut, angle);
					break;
				}
			}
		}
		break;
	}
	}
	return angle;
}

extern "C" void ClearActiveObjectFloors(XObj* object)
{
	if (object->mStatus.mFlags & 0x0200000000000000ULL) {
		object->mFloorMasks[1] = object->mFloorMasks[0];
		for (s32 i = 0; object->mFloors[i].mId != -1; i++) {
			if ((object->mFloors[i].mFlags & 1) && object->IsFloorOn(i)) {
				object->ClearFloor(i);
			}
		}
	}
}

static inline void ExpandRadius(f32 x, f32 z, f32& maxX, f32& maxZ)
{
	if (nw4r::math::FAbs(x) > maxX)
		maxX = nw4r::math::FAbs(x);
	if (nw4r::math::FAbs(z) > maxZ)
		maxZ = nw4r::math::FAbs(z);
}

extern "C" void UpdateObjectFloorXZExtent(XObj* object)
{
	object->mFloorXZExtent[0] = object->mFloorXZExtent[1] = NAN;
	if (!(object->mStatus.mFlags & 0x0200000000000000ULL))
		return;
	f32 maxX = 0.0f, maxZ = 0.0f;
	for (s32 i = 0; object->mFloors[i].mId != -1; ++i) {
		if (!(object->mFloors[i].mFlags & 1))
			continue;
		CVec origin((Vec) { 0, 0, 0 });
		Vec center  = object->mMoveScale * (object->mVec714 + GetFloorCenterOffset(&object->mFloors, i));
		Vec extent  = object->mMoveScale * GetFloorExtent(&object->mFloors, i);
		f32 baseYaw = object->mMoveRotate.y;
		f32 yaw     = baseYaw + GetFloorYawRadians(&object->mFloors, i);
		switch (object->mFloors[i].mId) {
		case 0:
		case 1: { // a disc
			CVec point(0, 0, 0);
			Mtx world, local, rotate, scale, result;
			PSMTXTrans(world, origin.x, origin.y, origin.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', yaw);
			PSMTXConcat(world, rotate, result);
			PSMTXConcat(result, local, result);
			PSMTXConcat(result, scale, result);
			PSMTXMultVec(result, &point, &point);
			f32 x = point.x + extent.x;
			f32 z = point.z + extent.z;
			ExpandRadius(x, z, maxX, maxZ);
			break;
		}
		case 2: { // a box
			Mtx world, local, rotate, scale, result;
			PSMTXTrans(world, origin.x, origin.y, origin.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', yaw);
			PSMTXConcat(world, rotate, result);
			PSMTXConcat(result, local, result);
			PSMTXConcat(result, scale, result);
			f32 h = (2.0f / (3.0f * nw4r::math::FrSqrt(3.0f))) * 0.5f;
			static Vec corners[8]
			    = { { -h, h, -h }, { h, h, -h }, { h, h, -h }, { h, h, h }, { h, h, h }, { -h, h, h }, { -h, h, h }, { -h, h, -h } };
			Vec points[8];
			PSMTXMultVecArray(result, corners, points, 8);
			for (s32 j = 0; j < 4; ++j)
				ExpandRadius(points[j].x, points[j].z, maxX, maxZ);
			break;
		}
		case 3: { // a wall segment
			Mtx world, local, rotate, turn, scale, result;
			PSMTXTrans(world, origin.x, origin.y, origin.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', baseYaw);
			PSMTXRotRad(turn, 'y', GetFloorYawRadians(&object->mFloors, i));
			PSMTXConcat(world, rotate, result);
			PSMTXConcat(result, local, result);
			PSMTXConcat(result, turn, result);
			PSMTXConcat(result, scale, result);
			static Vec ends[2] = { { -.5f, 0, 0 }, { .5f, 0, 0 } };
			Vec line[2];
			PSMTXMultVecArray(result, ends, line, 2);
			// retail scans four points after transforming two
			for (s32 j = 0; j < 4; ++j)
				ExpandRadius(line[j].x, line[j].z, maxX, maxZ);
			break;
		}
		case 5: { // a quad from this and the next three records
			Mtx world, rotate, scale, result;
			Vec corners[4];
			for (s32 j = 0; j < 4; ++j)
				corners[j] = object->mVec714 + GetFloorCenterOffset(&object->mFloors, i + j);
			Vec extent    = object->mMoveScale * GetFloorExtent(&object->mFloors, i);
			f32 baseAngle = object->mMoveRotate.y;
			f32 turnAngle = GetFloorYawRadians(&object->mFloors, i);
			f32 angle     = baseAngle + turnAngle;
			PSMTXTrans(world, origin.x, origin.y, origin.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', angle);
			PSMTXConcat(world, rotate, result);
			PSMTXConcat(result, scale, result);
			PSMTXMultVecArray(result, corners, corners, 4);
			for (s32 j = 0; j < 4; ++j)
				ExpandRadius(corners[j].x, corners[j].z, maxX, maxZ);
			break;
		}
		}
	}
	object->mFloorXZExtent[0] = fmax(maxX, maxZ);
	object->mFloorXZExtent[1] = fmin(maxX, maxZ);
}

extern "C" void UpdateObjectFloorHeights(XObj* object)
{
	for (u32 i = 0; i < ARRAY_SIZE(object->mFloorHeights); ++i)
		object->mFloorHeights[i] = NAN;
	object->mMaxFloorHeight = NAN;
	if (!(object->mStatus.mFlags & 0x0200000000000000ULL))
		return;
	object->mStatus.mFlags &= ~0x0010000000000000ULL;
	for (s32 i = 0; object->mFloors[i].mId != -1; ++i) { // the list ends at id -1
		if (!(object->mFloors[i].mFlags & 1))
			continue;
		Vec center  = object->mMoveScale * (object->mVec714 + GetFloorCenterOffset(&object->mFloors, i));
		Vec extent  = object->mMoveScale * GetFloorExtent(&object->mFloors, i);
		f32 baseYaw = object->mMoveRotate.y;
		f32 turn    = GetFloorYawRadians(&object->mFloors, i);
		f32 yaw     = baseYaw + turn;
		switch (object->mFloors[i].mId) {
		case 0:
		case 1: { // a disc: the top of its column
			CVec point(0.0f, 0.0f, 0.0f);
			Mtx world, local, rotate, scale, transform;
			PSMTXTrans(world, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', yaw);
			PSMTXConcat(world, rotate, transform);
			PSMTXConcat(transform, local, transform);
			PSMTXConcat(transform, scale, transform);
			PSMTXMultVec(transform, &point, &point);
			object->mFloorHeights[i] = point.y + extent.y;
			break;
		}
		case 2: { // a box: the top of its cube
			Mtx world, local, rotate, scale, transform;
			PSMTXTrans(world, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
			PSMTXTrans(local, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', yaw);
			PSMTXConcat(world, rotate, transform);
			PSMTXConcat(transform, local, transform);
			PSMTXConcat(transform, scale, transform);
			f32 h = (2.0f / (3.0f * nw4r::math::FrSqrt(3.0f))) * 0.5f; // cube corners at unit radius
			static Vec corners[8]
			    = { { -h, h, -h }, { h, h, -h }, { h, h, -h }, { h, h, h }, { h, h, h }, { -h, h, h }, { -h, h, h }, { -h, h, -h } };
			Vec points[8];
			PSMTXMultVecArray(transform, corners, points, 8);
			object->mFloorHeights[i] = points[0].y - 0.01f;
			break;
		}
		case 3: // a wall has no floor height
			break;
		case 5: { // a quad: it and the three records after it share one height
			Mtx translate, rotate, scaling, transform;
			Vec corners[4];
			for (s32 j = 0; j < 4; ++j)
				corners[j] = object->mVec714 + GetFloorCenterOffset(&object->mFloors, i + j);
			Vec scale     = object->mMoveScale * GetFloorExtent(&object->mFloors, i);
			f32 baseAngle = object->mMoveRotate.y;
			f32 turnAngle = GetFloorYawRadians(&object->mFloors, i);
			f32 angle     = baseAngle + turnAngle;
			PSMTXTrans(translate, object->mMoveTranslate.x, object->mMoveTranslate.y, object->mMoveTranslate.z);
			PSMTXScale(scaling, scale.x, scale.y, scale.z);
			PSMTXRotRad(rotate, 'y', angle);
			PSMTXConcat(translate, rotate, transform);
			PSMTXConcat(transform, scaling, transform);
			PSMTXMultVecArray(transform, corners, corners, 4);
			object->mFloorHeights[i] = object->mFloorHeights[i + 1] = object->mFloorHeights[i + 2] = object->mFloorHeights[i + 3]
			    = extent.y / 2.0f + corners[0].y - 0.01f;
			i += 3;
			break;
		}
		}
		if (__fpclassifyf(object->mMaxFloorHeight) == FP_NAN || object->mFloorHeights[i] > object->mMaxFloorHeight)
			object->mMaxFloorHeight = object->mFloorHeights[i];
	}
}

extern "C" void SelectHighestActiveFloor(XObj* object)
{
	object->mSelectedFloorHeight = NAN;
	for (s32 i = 0; object->mFloors[i].mId != -1; ++i) {
		if ((object->mFloors[i].mFlags & 1) && object->IsFloorOn(i)) {
			if (__fpclassifyf(object->mSelectedFloorHeight) == FP_NAN || object->mFloorHeights[i] > object->mSelectedFloorHeight) {
				object->mSelectedFloorIndex  = i;
				object->mSelectedFloorHeight = object->mFloorHeights[i];
			}
		}
	}
}

// NONMATCHING: retail keeps index in the frame and reads it again for each of the floor's values,
// as if its address were taken; the GameCube version has the same wall
extern "C" CVec GetFloorContactPosition(XObj* object, s32 index, const Vec* offset)
{
	if (!(object->mStatus.mFlags & 0x0200000000000000ULL))
		return object->mMoveTranslate; // that flag off: no floor contact to compute

	Vec displacement       = offset ? *offset : (Vec) { 0.0f, 0.0f, 0.0f };
	Vec position           = object->mMoveTranslate + displacement;
	Vec center             = object->mMoveScale * (object->mVec714 + GetFloorCenterOffset(&object->mFloors, index));
	Vec extent             = object->mMoveScale * GetFloorExtent(&object->mFloors, index);
	const XObjFloor& floor = object->mFloors[index];
	f32 yaw                = object->mMoveRotate.y + GetFloorYawRadians(&object->mFloors, index);
	f32 height;
	switch (floor.mId) {
	case 0:
	case 1: // a disc touches at its bottom, one unit down
		height = -1.0f;
		break;
	case 2: { // a box touches at its underside, half an edge down
		height = -(2.0f / (3.0f * nw4r::math::FrSqrt(3.0f))) * 0.5f;
		break;
	}
	default:
		height = NAN; // other shapes return the object's translation, offset ignored
	}
	if (__fpclassifyf(height) != FP_NAN) {
		Mtx translate, local, rotate, scale, result;
		PSMTXTrans(translate, position.x, position.y, position.z);
		PSMTXTrans(local, center.x, center.y, center.z);
		PSMTXScale(scale, extent.x, extent.y, extent.z);
		PSMTXRotRad(rotate, 'y', yaw);
		PSMTXConcat(translate, rotate, result);
		PSMTXConcat(result, local, result);
		PSMTXConcat(result, scale, result);
		CVec point(0.0f, height, 0.0f);
		PSMTXMultVec(result, &point, &point);
		return point;
	}
	return object->mMoveTranslate;
}

static inline void CountCrossedEdge(Vec& from, Vec& to, Vec* a, Vec* b, s32& outside, s32& crossed)
{
	f32 first = SignedTriangleArea2XZ(&from, a, b);
	f32 last  = SignedTriangleArea2XZ(&to, a, b);
	if (first < 0.0f) {
		++outside;
		if (last > 0.0f)
			++crossed;
	}
}

BOOL XObj::TestFloorCrossing(const Vec& start, const Vec& end)
{
	XObjFloor* floors = mFloors;
	if (!floors)
		return FALSE;
	if (mStatus.mFlags & 0x0400000000000000ULL)
		return FALSE;
	if (mStatus.mFlags & 0x4000000000000000ULL)
		return FALSE;
	CVec from(start);
	CVec extent;
	from.y = 0;
	Vec to = end;
	to.y   = 0; // floors are tested flat on the ground plane

	f32 rotation = mMoveRotate.y;
	for (s32 i = 0; floors[i].mId != -1; ++i) {
		CVec center  = mMoveScale * (mVec714 + GetFloorCenterOffset(&mFloors, i));
		extent       = mMoveScale * GetFloorExtent(&mFloors, i);
		f32 localYaw = GetFloorYawRadians(&mFloors, i);
		f32 yaw      = rotation + localYaw;
		switch (floors[i].mId) {
		case 0:
		case 1: { // a point: passed if the bearing to it swings through
			CVec point(0, 0, 0);
			Mtx transform;
			MakeFloorTransform(this, center, extent, yaw, transform);
			PSMTXMultVec(transform, &point, &point);
			point.y   = 0;
			f32 first = atan2(from.x - point.x, from.z - point.z);
			f32 last  = atan2(to.x - point.x, to.z - point.z);
			f32 diff  = WrapAngle(first - last);
			if (diff > 2 * THIRD_PI && diff < 4 * THIRD_PI)
				return TRUE;
			break;
		}
		case 2: { // a box, tested against its four side edges
			Mtx transform;
			MakeFloorTransform(this, center, extent, yaw, transform);
			f32 h = (2.0f / (3.0f * nw4r::math::FrSqrt(3.0f))) * 0.5f;
			static Vec corners[8]
			    = { { -h, h, -h }, { h, h, -h }, { h, h, -h }, { h, h, h }, { h, h, h }, { -h, h, h }, { -h, h, h }, { -h, h, -h } };
			Vec world[8];
			PSMTXMultVecArray(transform, corners, world, 8);
			s32 outside = 0, crossed = 0;
			for (s32 i = 0; i < 4; ++i) {
				Vec* a = &world[2 * i];
				Vec* b = &world[2 * i + 1];
				CountCrossedEdge(from, to, a, b, outside, crossed);
			}
			if (outside == crossed)
				return TRUE;
			break;
		}
		case 3: { // a line segment: the path crosses it when the sides swap
			Mtx world, offset, turn, local, scale, transform;
			PSMTXTrans(world, mMoveTranslate.x, mMoveTranslate.y, mMoveTranslate.z);
			PSMTXTrans(offset, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(turn, 'y', rotation);
			PSMTXRotRad(local, 'y', localYaw);
			PSMTXConcat(world, turn, transform);
			PSMTXConcat(transform, offset, transform);
			PSMTXConcat(transform, local, transform);
			PSMTXConcat(transform, scale, transform);
			static Vec ends[2] = { { -.5f, 0, 0 }, { .5f, 0, 0 } };
			Vec edge[2];
			PSMTXMultVecArray(transform, ends, edge, 2);
			f32 first = SignedTriangleArea2XZ(&from, &edge[0], &edge[1]);
			if (first * SignedTriangleArea2XZ(&to, &edge[0], &edge[1]) < 0)
				return TRUE;
			break;
		}
		case 5: { // a four-point polygon built from this and the next three floors
			Vec corners[4];
			for (s32 j = 0; j < 4; ++j)
				corners[j] = mVec714 + GetFloorCenterOffset(&mFloors, i + j);
			Vec size  = mMoveScale * GetFloorExtent(&mFloors, i);
			f32 angle = mMoveRotate.y + GetFloorYawRadians(&mFloors, i);
			Mtx translate, rotate, scale, transform;
			PSMTXTrans(translate, mMoveTranslate.x, mMoveTranslate.y, mMoveTranslate.z);
			PSMTXScale(scale, size.x, size.y, size.z);
			PSMTXRotRad(rotate, 'y', angle);
			PSMTXConcat(translate, rotate, transform);
			PSMTXConcat(transform, scale, transform);
			PSMTXMultVecArray(transform, corners, corners, 4);
			s32 outside = 0, crossed = 0;
			for (s32 i = 0; i < 4; ++i) {
				Vec* a = &corners[i];
				Vec* b = &corners[(i + 1) % 4];
				CountCrossedEdge(from, to, a, b, outside, crossed);
			}
			if (outside == crossed)
				return TRUE;
			i += 3; // its four points were this and the next three entries
			break;
		}
		}
	}
	return FALSE;
}

// NONMATCHING: retail stores the scaled x in a stack slot of its own, after the raw one, and loads mScale
// first; ours scales in place
void XObj::ProjectOffsetToScreen(const Vec* offset, f32* x, f32* y, f32* z, CCamera* camera)
{
	camera       = camera != NULL ? camera : &gGame.mMotionControlCamera.mCamera;
	Vec position = mMoveTranslate + *offset;
	f32 screenZ, screenY, screenX;
	GXProject(position.x, position.y, position.z, camera->mViewMtx, &camera->mIsOrtho, camera->mViewport, &screenX, &screenY, &screenZ);
	screenX *= camera->mScale;
	if (x != NULL)
		*x = screenX;
	if (y != NULL)
		*y = screenY;
	if (z != NULL)
		*z = screenZ;
}

BOOL XObj::ProjectVisibleBounds(f32* width, f32* height, CCamera* camera, f32 radius, f32 objectHeight)
{
	camera      = camera != NULL ? camera : &gGame.mMotionControlCamera.mCamera;
	f32 heading = camera->mView.mAngle.y;
	Vec left, right, bottom, top;
	Vec leftScreen, rightScreen, bottomScreen, topScreen;
	// three points on the circle and one raised by the height give its screen extent
	f32 angle = (PI + HALF_PI) + heading;
	left.x    = radius * (f32)sin(angle) + mMoveTranslate.x;
	left.y    = mMoveTranslate.y;
	left.z    = radius * (f32)cos(angle) + mMoveTranslate.z;
	camera->Project(left, &leftScreen);
	angle   = HALF_PI + heading;
	right.x = radius * (f32)sin(angle) + mMoveTranslate.x;
	right.y = mMoveTranslate.y;
	right.z = radius * (f32)cos(angle) + mMoveTranslate.z;
	camera->Project(right, &rightScreen);
	angle    = PI + heading;
	bottom.x = radius * (f32)sin(angle) + mMoveTranslate.x;
	bottom.y = mMoveTranslate.y;
	bottom.z = radius * (f32)cos(angle) + mMoveTranslate.z;
	camera->Project(bottom, &bottomScreen);
	top.x = radius * (f32)sin(heading) + mMoveTranslate.x;
	top.y = mMoveTranslate.y + objectHeight;
	top.z = radius * (f32)cos(heading) + mMoveTranslate.z;
	camera->Project(top, &topScreen);
	if (leftScreen.x >= gScreenLeft && rightScreen.x < gScreenRight && bottomScreen.y >= gScreenTop && topScreen.y < gScreenBottom
	    && topScreen.z > 0.0f && topScreen.z < 1.0f) {
		if (width != NULL)
			*width = nw4r::math::FAbs(rightScreen.x - leftScreen.x);
		if (height != NULL)
			*height = nw4r::math::FAbs(topScreen.y - bottomScreen.y);
		return TRUE;
	}
	return FALSE;
}

BOOL XObj::IsOutsideCameraDepth(CCamera* camera)
{
	if (mObject.m_pScnMdl != NULL) {
		nw4r::g3d::ResNode node = GetRootResNode();
		Vec position            = GetWorldPos(node);
		Vec screen;
		camera->Project(position, &screen);
		if (screen.z > 0.0f && screen.z < 1.0f)
			return FALSE; // inside the depth range: visible
		return TRUE;
	}
	return TRUE;
}

static inline void ExpandScreenBounds(const Vec& pt, f32& minX, f32& minY, f32& maxX, f32& maxY)
{
	if (pt.x < minX)
		minX = pt.x;
	if (pt.y < minY)
		minY = pt.y;
	if (pt.x > maxX)
		maxX = pt.x;
	if (pt.y > maxY)
		maxY = pt.y;
}

// the on-screen bounds of every floor that takes part in pointer picking
extern "C" void fn_800B4988(XObj* object)
{
	if (object->mFloors == NULL || !(object->mStatus.mFlags & 0x100) || !object->mScreenBoundsValid)
		return;

	CCamera* mainCamera   = &gGame.mMotionControlCamera.mCamera;
	CCamera camera        = *mainCamera;
	object->_6DC          = object->_6D8;
	object->_6D8          = 0;
	object->mScreenBottom = NAN;
	object->mScreenRight  = NAN;
	object->mScreenTop    = NAN;
	object->mScreenLeft   = NAN;
	object->mFloorTop     = NAN;
	object->mToppleOffset = (Vec) { 0.0f, 0.0f, 0.0f };

	s32 count  = 0;
	f32 height = NAN;
	for (s32 i = 0; object->mFloors[i].mId != -1; ++i) {
		XObjFloor* floor = &object->mFloors[i];
		s16 id           = floor->mId;
		if (!(floor->mFlags & 2) || id >= 3 || id < 0)
			continue;

		CVec pos   = object->mMoveTranslate;
		Vec center = object->mMoveScale * (object->mVec714 + GetFloorCenterOffset(&object->mFloors, i));
		Vec extent = object->mMoveScale * GetFloorExtent(&object->mFloors, i);
		f32 yaw    = object->mMoveRotate.y + GetFloorYawRadians(&object->mFloors, i);
		if (object->GetKind() == 0x2A0)
			pos = object->GetJointWorldPos(7);

		if (gGame.mStage == 14) {
			switch (object->_18C) {
			case 1:
			case 4:
				pos.y += 30.0f;
				break;
			case 3:
				extent.y *= 0.5f;
				break;
			case 10:
				extent.y *= 0.45f;
				pos.y -= 12.0f;
				break;
			}
		}

		Mtx transform, work, translate, scale;
		if (object->mBaseMtxPtr != NULL) {
			PSMTXTrans(translate, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXConcat(object->mBaseMtxPtr, translate, work);
			PSMTXConcat(work, scale, transform);
		} else {
			Mtx position, rotate;
			PSMTXTrans(position, pos.x, pos.y, pos.z);
			PSMTXTrans(translate, center.x, center.y, center.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotate, 'y', yaw);
			PSMTXConcat(position, rotate, work);
			PSMTXConcat(work, translate, work);
			PSMTXConcat(work, scale, transform);
		}

		CVec origin(0.0f, 0.0f, 0.0f);
		PSMTXMultVec(transform, &origin, &origin);
		nw4r::math::VEC3Add((nw4r::math::VEC3*)&object->mToppleOffset, (const nw4r::math::VEC3*)&object->mToppleOffset,
		                    (const nw4r::math::VEC3*)&origin);
		++count;

		Vec screen;
		camera.Project(origin, &screen);
		if (screen.z <= 0.0f || screen.z >= 1.0f)
			continue;
		f32 maxX = screen.x, maxY = screen.y;
		f32 minX = maxX, minY = maxY;
		Vec pt;

		switch (id) {
		case 0:
		case 1: {
			f32 angle     = camera.mView.mAngle.y;
			f32 angles[4] = { angle, HALF_PI + angle, PI + angle, (PI + HALF_PI) + angle };
			f32 xs[4]     = { extent.x * (f32)sin(angles[0]), extent.x * (f32)sin(angles[1]), extent.x * (f32)sin(angles[2]),
				              extent.x * (f32)sin(angles[3]) };
			f32 zs[4]     = { extent.z * (f32)cos(angles[0]), extent.z * (f32)cos(angles[1]), extent.z * (f32)cos(angles[2]),
				              extent.z * (f32)cos(angles[3]) };
			Vec points[8] = {
				origin + (Vec) { xs[0], extent.y, zs[0] },  origin + (Vec) { xs[1], extent.y, zs[1] },
				origin + (Vec) { xs[2], extent.y, zs[2] },  origin + (Vec) { xs[3], extent.y, zs[3] },
				origin + (Vec) { xs[0], -extent.y, zs[0] }, origin + (Vec) { xs[1], -extent.y, zs[1] },
				origin + (Vec) { xs[2], -extent.y, zs[2] }, origin + (Vec) { xs[3], -extent.y, zs[3] },
			};
			for (s32 j = 0; j < 8; ++j) {
				camera.Project(points[j], &pt);
				if (pt.z <= 0.0f || pt.z >= 1.0f)
					goto nextFloor;
				ExpandScreenBounds(pt, minX, minY, maxX, maxY);
			}
			height = origin.y + extent.y;
			break;
		}
		case 2: {
			f32 h                 = (2.0f / (3.0f * nw4r::math::FrSqrt(3.0f))) * 0.5f;
			static Vec corners[8] = { (Vec) { -h, h, -h },  (Vec) { h, h, -h },  (Vec) { h, h, h },  (Vec) { -h, h, h },
				                      (Vec) { -h, -h, -h }, (Vec) { h, -h, -h }, (Vec) { h, -h, h }, (Vec) { -h, -h, h } };
			Vec points[8];
			PSMTXMultVecArray(transform, corners, points, 8);
			for (s32 j = 0; j < 8; ++j) {
				camera.Project(points[j], &pt);
				if (pt.z <= 0.0f || pt.z >= 1.0f)
					goto nextFloor;
				ExpandScreenBounds(pt, minX, minY, maxX, maxY);
			}
			height = points[0].y - 0.01f;
			break;
		}
		}

		if (count > 0) {
			object->mToppleOffset.x /= count;
			object->mToppleOffset.y /= count;
			object->mToppleOffset.z /= count;
		}
		if (__fpclassifyf(minX) != FP_NAN && (__fpclassifyf(object->mScreenLeft) == FP_NAN || minX < object->mScreenLeft))
			object->mScreenLeft = minX;
		if (__fpclassifyf(minY) != FP_NAN && (__fpclassifyf(object->mScreenTop) == FP_NAN || minY < object->mScreenTop))
			object->mScreenTop = minY;
		if (__fpclassifyf(maxX) != FP_NAN && (__fpclassifyf(object->mScreenRight) == FP_NAN || maxX > object->mScreenRight))
			object->mScreenRight = maxX;
		if (__fpclassifyf(maxY) != FP_NAN && (__fpclassifyf(object->mScreenBottom) == FP_NAN || maxY > object->mScreenBottom))
			object->mScreenBottom = maxY;
		if (__fpclassifyf(object->mFloorTop) == FP_NAN || height > object->mFloorTop)
			object->mFloorTop = height;

	nextFloor:;
	}
}

// the object-world-callback's first pass: with the 0x800 flag the model draws mirrored - the
// move scale's X and Z negate, Y flips with the screen camera's orientation, and the yaw gains pi
void XObj::ExecCallbackA(nw4r::g3d::ChrAnmResult* pResult, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
	if (mStatus.mFlags & 0x800 && pFuncObj->GetCallbackNodeID() == 0) {
		CCamera* camera = gGame.GetScreenCamera();
		f32 bottom      = camera->mBottom;
		f32 top         = camera->mTop;
		s32 sign        = top < bottom ? -1 : 1;
		f32 scaleY      = mMoveScale.y;
		f32 scaleX      = mMoveScale.x;
		f32 scaleZ      = mMoveScale.z;
		f32 rotateY     = mMoveRotate.y;
		mMoveScale.x *= -1.0f;
		mMoveScale.y *= sign;
		mMoveScale.z *= -1.0f;
		mMoveRotate.y += PI;
		CObj::ExecCallbackA(pResult, mdl, pFuncObj);
		mMoveScale.y  = scaleY;
		mMoveScale.x  = scaleX;
		mMoveScale.z  = scaleZ;
		mMoveRotate.y = rotateY;
	} else {
		CObj::ExecCallbackA(pResult, mdl, pFuncObj);
	}
}

// the object-world-callback's second pass: copy the base matrix into the node's
// result slot, and with the flag set move the object's transform to the matrix's
void XObj::ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
	if (pFuncObj->GetCallbackNodeID() == 0 && mBaseMtxPtr != NULL) {
		nw4r::math::MTX34 mtx;
		PSMTXCopy(mBaseMtx, mtx);
		pManip->SetMtx(mtx);
		if (mStatus.mFlags & 0x0000400000000000ULL) {
			mMoveTranslate.x = mtx[0][3];
			mMoveTranslate.y = mtx[1][3];
			mMoveTranslate.z = mtx[2][3];
			HSD_MtxGetScale(mtx, &mMoveScale);
		}
	}
}

// the tint stage the game appends to every material (NW_Obj::InitColorTev): on the map and
// the tintable object kinds ExecCallback_CALC_MAT rewrites its last stage's inputs, on the
// rest it passes the previous color through. The padding byte the marker lives in is the
// original struct's dummy[6]; the asserts name the original files, xobj.cpp for the game's
// own checks and g3d_resmat_ac.h for the resource accessors'.
void XObj::ExecCallback_CALC_MAT(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param, void* info)
{
	if (timing == 4 && (mStatus.mFlags & 0x2)) {
		u32 numMats = mObject.m_resMdl.GetResMatNumEntries();
		if (numMats != 0) {
			for (u32 i = 0; i < numMats; i++) {
				nw4r::g3d::ResMat mat = mObject.m_resMdl.GetResMat(i);
				nw4r::g3d::ScnMdl::CopiedMatAccess access(mObject.m_pScnMdl, i);
				nw4r::g3d::ResTev tev(NULL);
				tev = access.GetResTev(false);
				if (!tev.IsValid()) {
					tev = mat.GetResTev();
				}
				NW4RAssert_FileLine("xobj.cpp", 0xF0E, tev.IsValid());
				if (tev.ptr()->dummy[6] == UPDATED_TEV_MAGIC_NUMBER) {
					nw4r::g3d::ResGenMode genMode = access.GetResGenMode(false);
					if (!genMode.IsValid()) {
						genMode = mat.GetResGenMode();
					}
					NW4RAssert_FileLine("xobj.cpp", 0xF15, genMode.IsValid());
					nw4r::g3d::ResTexSrt texSrt = access.GetResTexSrt(false);
					if (!texSrt.IsValid()) {
						texSrt = mat.GetResTexSrt();
					}
					NW4RAssert_FileLine("xobj.cpp", 0xF1B, texSrt.IsValid());
					// the last tex coord's flag nibble, TexSrt::FLAGSET_IDENTITY
					texSrt.SetTexSrtFlag(genMode.GXGetNumTexGens() - 1, 0xF);
					GXTevStageID stage = (GXTevStageID)(genMode.GXGetNumTevStages() - 1);
					s32 floorIdx       = gGame.GetPlayer()->mFloorContactObjects[0];
					if ((mAttr.mObjData != NULL ? GetDataCategory(mAttr.mObjData) : -1) == 3) {
						// the map: blend while the object the player stands on is a
						// tintable kind, or while he is within a meter above the map
						if (floorIdx >= 0) {
							XObj* stood = gGame.mXObjs.mObjects[floorIdx];
							switch (stood->GetKind()) {
							case 0x20:
							case 0x54:
							case 0x10C:
								tev.GXSetTevColorIn(stage, GX_CC_CPREV, GX_CC_KONST, GX_CC_TEXA, GX_CC_ZERO);
								break;
							default:
								if (gGame.GetPlayer()->GetPos()->y - GetPos()->y < 1.0f) {
									tev.GXSetTevColorIn(stage, GX_CC_CPREV, GX_CC_KONST, GX_CC_TEXA, GX_CC_ZERO);
								} else {
									tev.GXSetTevColorIn(stage, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
								}
							}
						} else {
							tev.GXSetTevColorIn(stage, GX_CC_CPREV, GX_CC_KONST, GX_CC_TEXA, GX_CC_ZERO);
						}
						tev.DCStore(false);
					} else {
						switch (GetKind()) {
						case 0x20:
						case 0x54:
						case 0x10C:
							if (floorIdx < 0 || floorIdx == GetStagePlacementIndex(mCoord.mPlacement)) {
								tev.GXSetTevColorIn(stage, GX_CC_CPREV, GX_CC_KONST, GX_CC_TEXA, GX_CC_ZERO);
							} else {
								tev.GXSetTevColorIn(stage, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
							}
							tev.DCStore(false);
						}
					}
				}
			}
		}
	}
	CObj::ExecCallback_CALC_MAT(timing, obj, param, info);
}

// the GameCube's cjanim.cpp function, the Wii keeps it as a free function too;
// the anchor and limits it reads moved into the object's CAnmQueue on the Wii
extern "C" BOOL SetClampedPushPositionXZ(XObj* object, const Vec* direction, u8 axes, f32 x, f32 z)
{
	BOOL changed = FALSE;
	if (__fpclassifyf(object->mAnmQueue.mAnchorX) == FP_NAN || __fpclassifyf(object->mAnmQueue.mAnchorZ) == FP_NAN) {
		object->SetTranslateX(x);
		object->SetTranslateZ(z);
	} else if (object->mAnmQueue.mAnchorX == x && object->mAnmQueue.mAnchorZ == z) {
		object->SetTranslateX(x);
		object->SetTranslateZ(z);
	} else {
		Mtx rotation;
		Vec displacement;
		PSMTXRotRad(rotation, 'y', -object->mMoveRotate.y);
		displacement.x = object->mAnmQueue.mAnchorX - x;
		displacement.z = object->mAnmQueue.mAnchorZ - z;
		displacement.y = 0.0f;
		PSMTXMultVec(rotation, &displacement, &displacement);
		if (axes & 1) {
			if (direction->x > 0.0f && displacement.x < object->mAnmQueue.mLimitPosX) {
				displacement.x = object->mAnmQueue.mLimitPosX;
				changed        = TRUE;
			} else if (direction->x < 0.0f && displacement.x > object->mAnmQueue.mLimitNegX) {
				displacement.x = object->mAnmQueue.mLimitNegX;
				changed        = TRUE;
			}
		}
		if (axes & 2) {
			if (direction->z > 0.0f && displacement.z < object->mAnmQueue.mLimitPosZ) {
				displacement.z = object->mAnmQueue.mLimitPosZ;
				changed        = TRUE;
			} else if (direction->z < 0.0f && displacement.z > object->mAnmQueue.mLimitNegZ) {
				displacement.z = object->mAnmQueue.mLimitNegZ;
				changed        = TRUE;
			}
		}
		PSMTXRotRad(rotation, 'y', object->mMoveRotate.y);
		PSMTXMultVec(rotation, &displacement, &displacement);
		object->SetTranslateX(object->mAnmQueue.mAnchorX - displacement.x);
		object->SetTranslateZ(object->mAnmQueue.mAnchorZ - displacement.z);
	}
	return changed;
}

// probes the stage map under the object's position and refreshes its mFloorHit,
// the height clamped up to minHeight; TRUE when the map has a triangle there
extern "C" BOOL QueryMapFloorHeight(XObj* object, f32 minHeight)
{
	XObjMap* map = (XObjMap*)gGame.mXObjs.mPools[3].mObjects;
	if (fn_800C98E0(map, object->GetPos(), -1, &object->mFloorHit)) {
		if (object->mFloorHit.mHeight < minHeight)
			object->mFloorHit.mHeight = minHeight;
		return TRUE;
	}
	return FALSE;
}

// fn_800B650C, the GameCube cjanim.cpp's QueryObjectFloorHeight: the highest floor
// under the position across the map and every live object
extern "C" f32 QueryObjectFloorHeight(XObj* self, f32 radius, f32 height)
{
	Vec* pos     = &self->mMoveTranslate;
	XObjMap* map = (XObjMap*)gGame.mXObjs.mPools[3].mObjects;
	if (!fn_800C98E0(map, pos, self->mFloorHit.mTriangle, &self->mFloorHit)) {
		self->mFloorHit.mTriangle = -1;
		self->mFloorHit.mTrigon   = -1;
		self->mFloorHit.mHeight   = self->mMoveTranslate.y;
	}
	f32 best = self->mFloorHit.mHeight;
	CVec push, contact;
	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
		XObj* object = gGame.mXObjs.mObjects[i];
		if (!(object->mStatus.mFlags & 0x1) || !(object->mStatus.mFlags & 0x10000) || object->mStatus.mFlags & 0x100000 || object == self) {
			continue;
		}
		CVec* otherPos = object->GetPos();
		f32 dx         = otherPos->x - pos->x;
		f32 dz         = otherPos->z - pos->z;
		f32 dist       = nw4r::math::FSqrt(dx * dx + dz * dz);
		if (dist > 100.0f + (radius + object->mFloorXZExtent[0]))
			continue;
		s32 cursor = 0;
		while (cursor != -1) {
			CVec from(*pos), to(*pos);
			u32 hit = object->TestFloorCollision(&from, &to, radius, height, &push, &contact, &cursor, 0);
			if (hit & 1) {
				f32 floorHeight = object->mFloorHeights[object->mHitFloorIndex];
				if (__fpclassifyf(floorHeight) != FP_NAN && self->mMoveTranslate.y + 1.0f >= floorHeight && floorHeight >= best)
					best = floorHeight;
			}
		}
	}
	if (best > self->mFloorHit.mHeight)
		self->mFloorHit.mHeight = best;
	return self->mFloorHit.mHeight;
}

void XObj::SetColor(s32 index, u8 red, u8 green, u8 blue, f32 time)
{
	mAnmQueue.mColorStep[index].mTarget.x = red;
	mAnmQueue.mColorStep[index].mTarget.y = green;
	mAnmQueue.mColorStep[index].mTarget.z = blue;
	if (time == 0.0f) {
		mAnmQueue.mColorStep[index].mValue.x = red;
		mAnmQueue.mColorStep[index].mValue.y = green;
		mAnmQueue.mColorStep[index].mValue.z = blue;
		mAnmQueue.mColorStep[index].mSpeed.x = mAnmQueue.mColorStep[index].mSpeed.y = mAnmQueue.mColorStep[index].mSpeed.z = 0.0f;
	} else {
		mAnmQueue.mColorStep[index].mSpeed.x = ((f32)red - mAnmQueue.mColorStep[index].mValue.x) / (gRefreshRate * time);
		mAnmQueue.mColorStep[index].mSpeed.y = ((f32)green - mAnmQueue.mColorStep[index].mValue.y) / (gRefreshRate * time);
		mAnmQueue.mColorStep[index].mSpeed.z = ((f32)blue - mAnmQueue.mColorStep[index].mValue.z) / (gRefreshRate * time);
	}
}

BOOL XObj::ReceivePlugPower(f32 amount)
{
	return TRUE;
}

void XObj::OnHitFromPosition(const Vec& position, f32 strength)
{
	if (mStatus.mFlags & 0x0000080000000000ULL) {
		// a hit of the required force raises event 2001, less raises 2000
		if (strength >= (s32)GetPlayerActionParameter(31) / 100.0f) {
			TriggerObjectEvent(this, -1, 2001);
		} else {
			TriggerObjectEvent(this, -1, 2000);
		}
	}
}

void XObj::OnSquirterHit(const Vec* contact, s32 value, s32 tint)
{
	if (mStatus.mFlags & 0x0000080000000000ULL) { // flag means: has a hit event
		const void* script = this->GetEventScript();
		if (!IsPlayerBlockingEvents(gGame.GetPlayer())) {
			StartOrQueueEventScript(&gGame.mEvt, (u8*)script, this, -1,
			                        (s16)((u32)value + 3000)); // squirts reach the script as 3000 + value
		}
	}
}

BOOL XObj::OnItemUsed(const Vec* position, s32 value)
{
	if (mStatus.mFlags & 0x0000040000000000ULL) { // flag means: has an item-use event
		if (value == 56)
			return FALSE; // item 56 never triggers it
		const void* script = this->GetEventScript();
		if (!IsPlayerBlockingEvents(gGame.GetPlayer())) {
			StartOrQueueEventScript(&gGame.mEvt, (u8*)script, this, (s16)value, -1);
		}
		return TRUE;
	}
	return FALSE;
}

// Update reports the pointer sweep; XObj only notes the over flag
s32 XObj::vf208(const Vec* pointer, const Vec* motion, u8 over, f32 speed)
{
	_6D8 = over;
	return 0;
}

// the per-kind event node tables in this file's .data (lbl_80302300):
// a record's key packs the event args four bits each behind a seed bit and names
// the model node they select; a kind without a match resolves to node 0
struct AnimNodeRecord {
	u64 mKey;          // _00
	const char* mName; // _08, NULL ends the records
	u32 _C;
};
struct AnimNodeTable {
	s32 mKind;                      // _00, -1 ends the table
	const AnimNodeRecord* mRecords; // _04
};
extern "C" const AnimNodeTable lbl_80302300[];

// fn_800B6BD8: the node name for the record matching the packed args
static const char* FindAnimNodeName(XObj* object, s32 count, s32* args)
{
	u64 key = 1;
	for (s32 i = 0; i < count; ++i)
		key = key << 4 | (args[i] & 0xFLL);
	const AnimNodeRecord* records = NULL;
	for (s32 i = 0; lbl_80302300[i].mKind >= 0; ++i) {
		if (lbl_80302300[i].mKind == object->GetKind()) {
			records = lbl_80302300[i].mRecords;
			break;
		}
	}
	const char* name = NULL;
	if (records != NULL) {
		for (s32 i = 0; records[i].mName != NULL; ++i) {
			if (records[i].mKey == key) {
				name = records[i].mName;
				break;
			}
		}
	}
	if (name != NULL) {
		return name;
	}
	return NULL;
}

nw4r::g3d::ResNode XObj::vf280(s32 count, s32* args)
{
	const char* name = FindAnimNodeName(this, count, args);
	if (name != NULL)
		return GetResNode(name);
	return GetResNode((u32)0);
}

CVec XObj::vf288(s32 count, s32* args)
{
	const char* name = FindAnimNodeName(this, count, args);
	if (name != NULL)
		return GetJointWorldPos(name);
	return GetJointWorldPos((u32)0);
}
// the per-kind animation event callbacks (retail 0x800B6F00-0x800BCBC4):
// AssignAnimEventCallback puts the one for the object's kind on it; the
// animation stepper calls it while an animation with event frames plays.
// Each starts the kind's effect on the named model node when the frame
// condition holds; kind is the event's kind, frame the animation's current
// frame and target the event's frame (0 marks an event without one)

static inline void StartNodeEffect(XObj* object, const char* node, u32 effect, s32 group)
{
	MtxP mtx             = object->GetWorldMtx(node);
	EffectInstance* inst = fn_800A11A4((EffectInstance*)&gGame.mEvtPtcl, effect, group);
	if (inst != NULL) {
		inst->mtx = mtx;
		UpdateEffectMtx(inst);
	}
}

// kind 302: the cylinder node's loop effect
static void AnimEventCyl295(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 3)
		return;
	if (frame == 0.0f || prev > frame)
		StartNodeEffect(object, "cyl295", 0x83, 0);
}

// kind 397: the particle burst on the ptcl5..ptcl18 nodes
static void AnimEventPtcl397(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (prev < 149.0f && frame >= 149.0f) {
		StartNodeEffect(object, "ptcl5", 0x36, 0);
		StartNodeEffect(object, "ptcl6", 0x36, 0);
		StartNodeEffect(object, "ptcl7", 0x36, 0);
		StartNodeEffect(object, "ptcl8", 0x36, 0);
		StartNodeEffect(object, "ptcl9", 0x36, 0);
		StartNodeEffect(object, "ptcl10", 0x36, 0);
		StartNodeEffect(object, "ptcl12", 0x36, 0);
		StartNodeEffect(object, "ptcl13", 0x36, 0);
		StartNodeEffect(object, "ptcl16", 0x36, 0);
		StartNodeEffect(object, "ptcl17", 0x36, 0);
		StartNodeEffect(object, "ptcl18", 0x36, 0);
	}
}

// kind 405: the kettle's steam
static void AnimEventKettle(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (prev < 4.0f && frame >= 4.0f)
		StartNodeEffect(object, "kettle_ptcl01", 0x43, 0);
}

// kind 406: the teacup's steam
static void AnimEventTeacup(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))
		StartNodeEffect(object, "ptcl_teacup", 0x44, 0);
}

// kind 424: one effect per event kind on the same node
static void AnimEventPtcl(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "ptcl", 0x30, 0);
	} else if (kind == 2 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "ptcl", 0x31, 0);
	}
}

// kind 428: the eyes' sparkle on every eye node
static void AnimEventEyes(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
		StartNodeEffect(object, "eye_l", 0x33, 1);
		StartNodeEffect(object, "eye_l1", 0x33, 1);
		StartNodeEffect(object, "eye_l2", 0x33, 1);
		StartNodeEffect(object, "eye_r1", 0x33, 1);
		StartNodeEffect(object, "eye_r2", 0x33, 1);
		StartNodeEffect(object, "eye_r3", 0x33, 1);
		StartNodeEffect(object, "eye_r4", 0x33, 1);
		StartNodeEffect(object, "eye_r5", 0x33, 1);
		StartNodeEffect(object, "eye_r6", 0x33, 1);
		StartNodeEffect(object, "eye_r7", 0x33, 1);
		StartNodeEffect(object, "eye_r8", 0x33, 1);
		StartNodeEffect(object, "eye_r9", 0x33, 1);
		StartNodeEffect(object, "eye_r10", 0x33, 1);
		StartNodeEffect(object, "eye_r11", 0x33, 1);
		StartNodeEffect(object, "eye_r12", 0x33, 1);
		StartNodeEffect(object, "eye_r13", 0x33, 1);
		StartNodeEffect(object, "eye_r14", 0x33, 1);
		StartNodeEffect(object, "eye_r15", 0x33, 1);
		StartNodeEffect(object, "eye_r16", 0x33, 1);
	}
}

// kind 431: the same diary effect on two different events
static void AnimEventBbNikki(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "bb_nikki", 0x46, 0);
	} else if (kind == 2 && prev < 51.0f && frame >= 51.0f) {
		StartNodeEffect(object, "bb_nikki", 0x46, 0);
	}
}

// kind 435: both scare effects at once
static void AnimEventTompScare(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
		StartNodeEffect(object, "fx_tomp_scare3", 0x38, 1);
		StartNodeEffect(object, "fx_tomp_scare4", 0x38, 1);
	}
}

// kind 486: the fan's right, left and center blades
static void AnimEventFan(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "migi1", 0x85, 0);
		StartNodeEffect(object, "migi2", 0x85, 0);
		StartNodeEffect(object, "migi3", 0x85, 0);
		StartNodeEffect(object, "migi4", 0x85, 0);
		StartNodeEffect(object, "migi5", 0x85, 0);
	} else if (kind == 2) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "hidari1", 0x86, 0);
		} else if (prev < 7.0f && frame >= 7.0f) {
			StartNodeEffect(object, "hidari2", 0x86, 0);
		} else if (prev < 14.0f && frame >= 14.0f) {
			StartNodeEffect(object, "hidari3", 0x86, 0);
		} else if (prev < 21.0f && frame >= 21.0f) {
			StartNodeEffect(object, "hidari4", 0x86, 0);
		} else if (prev < 28.0f && frame >= 28.0f) {
			StartNodeEffect(object, "hidari5", 0x86, 0);
		}
	} else if (kind == 3 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "center", 0x89, 0);
	} else if (kind == 4) {
		if (prev < 39.0f && frame >= 39.0f) {
			StartNodeEffect(object, "hidari1", 0x8a, 0);
			StartNodeEffect(object, "hidari1", 0x8b, 0);
		} else if (prev < 20.0f && frame >= 20.0f) {
			StartNodeEffect(object, "hidari2", 0x8a, 0);
			StartNodeEffect(object, "hidari2", 0x8b, 0);
			StartNodeEffect(object, "hidari3", 0x8a, 0);
			StartNodeEffect(object, "hidari3", 0x8b, 0);
		} else if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "hidari4", 0x8a, 0);
			StartNodeEffect(object, "hidari4", 0x8b, 0);
			StartNodeEffect(object, "hidari5", 0x8a, 0);
			StartNodeEffect(object, "hidari5", 0x8b, 0);
		}
	}
}

// kind 614: warp-in on event 2, warp-out on event 3
static void AnimEventLeticWarp(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 2 && prev < 3.0f && frame >= 3.0f) {
		StartNodeEffect(object, "fx_leticwarp_in_ptcl", 0x3d, 0);
	} else if (kind == 3 && prev < 3.0f && frame >= 3.0f) {
		StartNodeEffect(object, "fx_leticwarp_out_ptcl", 0x3e, 0);
	}
}

// kind 626
static void AnimEventZactGicco(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (prev < 76.0f && frame >= 76.0f)
		StartNodeEffect(object, "fx_zact_gicco1", 0x24, 1);
}

// kind 628: the frog's two jumps
static void AnimEventZactFrog(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (prev < 15.0f && frame >= 15.0f) {
		StartNodeEffect(object, "fx_zact_frog_ptcl", 0x40, 1);
	} else if (prev < 29.0f && frame >= 29.0f) {
		StartNodeEffect(object, "fx_zact_frog_ptcl2", 0x41, 1);
	}
}

// kind 629: the injury shock first, the lasting effect after
static void AnimEventZactInjured(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (prev < 18.0f && frame >= 18.0f) {
		StartNodeEffect(object, "fx_zact_injured_shock", 0x40, 1);
	} else if (prev < 14.0f && frame >= 14.0f) {
		StartNodeEffect(object, "fx_zact_injured_ptcl", 0x40, 1);
	}
}

// kind 630: the pajamas' effect at three frames
static void AnimEventPajamas(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (prev < 2.0f && frame >= 2.0f) {
		StartNodeEffect(object, "fx_pajamas_ptcl", 0x16, 1);
	} else if (prev < 22.0f && frame >= 22.0f) {
		StartNodeEffect(object, "fx_pajamas_ptcl", 0x16, 1);
	} else if (prev < 42.0f && frame >= 42.0f) {
		StartNodeEffect(object, "fx_pajamas_ptcl", 0x16, 1);
	}
}

// kind 786: one effect per event kind on the same node
static void AnimEventFxPtcl(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && prev < 2.0f && frame >= 2.0f) {
		StartNodeEffect(object, "fx_ptcl", 0x0, 0);
	} else if (kind == 2 && prev < 2.0f && frame >= 2.0f) {
		StartNodeEffect(object, "fx_ptcl", 0x12, 0);
	} else if (kind == 3 && prev < 2.0f && frame >= 2.0f) {
		StartNodeEffect(object, "fx_ptcl", 0x13, 0);
	} else if (kind == 4 && prev < 2.0f && frame >= 2.0f) {
		StartNodeEffect(object, "fx_ptcl", 0x4a, 0);
	}
}

// kind 787: the warp zone and its charge-ok nodes
static void AnimEventWarpzone(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))) {
		StartNodeEffect(object, "fx_warpzone_ptcl", 0x48, 1);
	} else if (kind == 3 && ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))) {
		StartNodeEffect(object, "chrgeOK1", 0xab, 0);
		StartNodeEffect(object, "chrgeOK2", 0xab, 0);
		StartNodeEffect(object, "chrgeOK3", 0xab, 0);
	} else if (kind == 4) {
		if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
			StartNodeEffect(object, "chrgeOK1", 0xac, 0);
			StartNodeEffect(object, "chrgeOK2", 0xac, 0);
			StartNodeEffect(object, "chrgeOK3", 0xac, 0);
		} else if (prev < 41.0f && frame >= 41.0f) {
			StartNodeEffect(object, "chrgeOK1", 0xac, 0);
			StartNodeEffect(object, "chrgeOK2", 0xac, 0);
			StartNodeEffect(object, "chrgeOK3", 0xac, 0);
		}
	} else if (kind == 5 && ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))) {
		StartNodeEffect(object, "chrgeOK1", 0xac, 0);
		StartNodeEffect(object, "chrgeOK2", 0xac, 0);
		StartNodeEffect(object, "chrgeOK3", 0xac, 0);
	}
}

// kind 832: the ghost's effect
static void AnimEventGhost(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))
		StartNodeEffect(object, "fx_ghost_ptcl", 0x47, 1);
}

// kind 842
static void AnimEventCbDoor(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 2)
		return;
	if (prev < 2.0f && frame >= 2.0f)
		StartNodeEffect(object, "fx_cbdoor_ptcl", 0x49, 0);
}

// kind 849: the torch stand's particle nodes
static void AnimEventTorch849(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "ptcl1", 0x53, 0);
			StartNodeEffect(object, "ptcl2", 0x53, 0);
			StartNodeEffect(object, "ptcl3", 0x53, 0);
			StartNodeEffect(object, "ptcl4", 0x53, 0);
			StartNodeEffect(object, "ptcl5", 0x53, 0);
			StartNodeEffect(object, "ptcl6", 0x53, 0);
			StartNodeEffect(object, "ptcl7", 0x53, 0);
			StartNodeEffect(object, "ptcl8", 0x53, 0);
			StartNodeEffect(object, "ptcl9", 0x53, 0);
			StartNodeEffect(object, "ptcl10", 0x53, 0);
		}
	} else if (kind == 2) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "torch_ptcl", 0x79, 0);
		} else if (prev < 160.0f && frame >= 160.0f) {
			StartNodeEffect(object, "torch_ptcl", 0x79, 0);
		}
	} else if (kind == 3) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "torch_ptcl", 0x79, 0);
		} else if (prev < 59.0f && frame >= 59.0f) {
			StartNodeEffect(object, "torch_ptcl", 0x4b, 0);
			StartNodeEffect(object, "torch_ptcl", 0x4c, 0);
		}
	} else if (kind == 4) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "torch_ptcl", 0x79, 0);
		} else if (prev < 59.0f && frame >= 59.0f) {
			StartNodeEffect(object, "torch_ptcl", 0x4b, 0);
			StartNodeEffect(object, "torch_ptcl", 0x4c, 0);
		}
	} else if (kind == 5) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "torch_ptcl", 0x79, 0);
		} else if (prev < 59.0f && frame >= 59.0f) {
			StartNodeEffect(object, "torch_ptcl", 0x4b, 0);
			StartNodeEffect(object, "torch_ptcl", 0x4c, 0);
		}
	} else if (kind == 6) {
		if (frame == 0.0f || prev > frame)
			StartNodeEffect(object, "torch_ptcl", 0x79, 0);
	} else if (kind == 7) {
		if (prev < 289.0f && frame >= 289.0f) {
			StartNodeEffect(object, "ptcl1", 0x53, 0);
			StartNodeEffect(object, "ptcl2", 0x53, 0);
		} else if (prev < 49.0f && frame >= 49.0f) {
			StartNodeEffect(object, "ptcl11", 0x54, 0);
		}
	}
}

// kind 854: the torch, lit and burning
static void AnimEventTorchPtcl(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1) {
		if (prev < 2.0f && frame >= 2.0f) {
			StartNodeEffect(object, "torch_ptcl", 0x4b, 0);
			StartNodeEffect(object, "torch_ptcl", 0x4c, 0);
		}
	} else if (kind == 3) {
		if (prev < 2.0f && frame >= 2.0f) {
			StartNodeEffect(object, "torch_ptcl", 0x4b, 0);
			StartNodeEffect(object, "torch_ptcl", 0x4c, 0);
		}
	} else if (kind == 4) {
		if (prev < 2.0f && frame >= 2.0f) {
			StartNodeEffect(object, "torch_ptcl", 0x4b, 0);
		}
	}
}

// kind 856: the welding tools' sparks
static void AnimEventWeldingTools(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (frame == 0.0f || prev > frame)
		StartNodeEffect(object, "welding_tools", 0x80, 0);
}

// kind 870: two effects on the same node
static void AnimEventObj30(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 2)
		return;
	if (frame == 0.0f || prev > frame) {
		StartNodeEffect(object, "obj30", 0x66, 0);
		StartNodeEffect(object, "obj30", 0x67, 0);
	}
}

// kind 881: the eye short circuit and battery effects
static void AnimEventEyeShort(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && ((prev < 0.0f && frame >= 0.0f) || prev > frame)) {
		StartNodeEffect(object, "elec_ptcl2", 0xf, 0);
	} else if (kind == 3 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "air_ptcl1", 0x5d, 0);
	} else if (kind == 4 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "fx_deca_battery2", 0x1a, 0);
	} else if (kind == 5 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "fx_deca_battery2", 0x5e, 0);
	} else if (kind == 6) {
		if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
			StartNodeEffect(object, "eye_short1", 0x91, 0);
			StartNodeEffect(object, "eye_short3", 0x91, 0);
		} else if (prev < 3.0f && frame >= 3.0f) {
			StartNodeEffect(object, "eye_short2", 0x91, 0);
		} else if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "eye_short5", 0x91, 0);
		}
	} else if (kind == 7) {
		if (prev < 3.0f && frame >= 3.0f) {
			StartNodeEffect(object, "eye_short1", 0x92, 0);
			StartNodeEffect(object, "eye_short2", 0x92, 0);
		} else if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
			StartNodeEffect(object, "eye_short3", 0x92, 0);
			StartNodeEffect(object, "eye_short4", 0x92, 0);
		} else if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "eye_short5", 0x92, 0);
		}
	} else if (kind == 8 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "eye_short1", 0x92, 0);
		StartNodeEffect(object, "eye_short2", 0x92, 0);
		StartNodeEffect(object, "eye_short3", 0x92, 0);
		StartNodeEffect(object, "eye_short4", 0x92, 0);
		StartNodeEffect(object, "eye_short6", 0x93, 0);
		StartNodeEffect(object, "eye_short7", 0x93, 0);
	} else if (kind == 9) {
		if (prev < 34.0f && frame >= 34.0f) {
			StartNodeEffect(object, "eye_short1", 0x94, 0);
		} else if (prev < 10.0f && frame >= 10.0f) {
			StartNodeEffect(object, "eye_short4", 0x94, 0);
		} else if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "eye_short5", 0x94, 0);
		} else if (prev < 49.0f && frame >= 49.0f) {
			StartNodeEffect(object, "fx_deca_battery2", 0x96, 0);
			StartNodeEffect(object, "fx_deca_battery2", 0x95, 0);
		}
	}
}

// kind 930: the twin's start and first effects
static void AnimEventGiccoTwinB01(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1) {
		if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
			StartNodeEffect(object, "fx_gicco_twinb01_ptcl1", 0x9d, 0);
		} else if (prev < 2.0f && frame >= 2.0f) {
			StartNodeEffect(object, "first_ptcl2", 0xa0, 0);
		}
	} else if (kind == 2 && prev < 2.0f && frame >= 2.0f) {
		StartNodeEffect(object, "first_ptcl01", 0x57, 0);
	} else if (kind == 3 && ((prev < 0.0f && frame >= 0.0f) || prev > frame)) {
		StartNodeEffect(object, "first_ptcl2", 0xa1, 0);
	}
}

// kind 931: the toolbox's three nodes, two effects each
static void AnimEventTb01(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if ((prev < 0.0f && frame >= 0.0f) || prev > frame) {
		StartNodeEffect(object, "tb01_ptcl01", 0xa2, 0);
		StartNodeEffect(object, "tb01_ptcl01", 0x1, 0);
		StartNodeEffect(object, "tb01_ptcl2", 0xa2, 0);
		StartNodeEffect(object, "tb01_ptcl2", 0x1, 0);
		StartNodeEffect(object, "tb01_ptcl3", 0xa2, 0);
		StartNodeEffect(object, "tb01_ptcl3", 0x1, 0);
	}
}

// kind 932: the twin's two effects, far apart in the animation
static void AnimEventGiccoTwinB03(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (prev < 199.0f && frame >= 199.0f) {
		StartNodeEffect(object, "fx_gicco_twinb03_ptcl", 0x9e, 0);
	} else if (prev < 19.0f && frame >= 19.0f) {
		StartNodeEffect(object, "ptcl1", 0x9f, 0);
	}
}

// kind 934: the rain effect
static void AnimEventRain(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))
		StartNodeEffect(object, "rain_ptcl1", 0x56, 0);
}

// kind 939: catching a cold, then the beam's stages
static void AnimEventCatchACold(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "catch_a_cold_ptcl", 0x4d, 0);
	} else if (kind == 3 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "beam_ptcl", 0x58, 0);
	} else if (kind == 4 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "beam_ptcl", 0x58, 0);
	} else if (kind == 5 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "beam_ptcl", 0x58, 0);
	} else if (kind == 6 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "beam_ptcl", 0x59, 0);
	} else if (kind == 7 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "beam_ptcl", 0x59, 0);
	}
}

// kind 995: the clock's second hand, one effect per event kind
static void AnimEventSecond(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "second", 0x61, 0);
	} else if (kind == 2 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "second", 0x62, 0);
	}
}

// kind 1034: two effects on two nodes
static void AnimEventPtcl01(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (frame == 0.0f || prev > frame) {
		StartNodeEffect(object, "ptcl01", 0x6b, 0);
		StartNodeEffect(object, "ptcl2", 0x6c, 0);
	}
}

// kind 1035: the pirate boat's two effects at once
static void AnimEventPirateBoat(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
		StartNodeEffect(object, "fx_pirateboat_ptcl", 0x64, 0);
		StartNodeEffect(object, "fx_pirateboat_ptcl1", 0x64, 0);
	}
}

// kind 1036: the energy node's charge-up sparks
static void AnimEventEnergyPtcl(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 2 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "energy_ptcl_root", 0x6f, 0);
	} else if (kind == 3) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "energy_ptcl_root", 0x6f, 0);
		} else if ((prev < 12.0f && frame >= 12.0f) || (prev < 24.0f && frame >= 24.0f) || (prev < 36.0f && frame >= 36.0f)
		           || (prev < 48.0f && frame >= 48.0f) || (prev < 60.0f && frame >= 60.0f) || (prev < 72.0f && frame >= 72.0f)
		           || (prev < 84.0f && frame >= 84.0f) || (prev < 96.0f && frame >= 96.0f) || (prev < 108.0f && frame >= 108.0f)
		           || (prev < 120.0f && frame >= 120.0f) || (prev < 132.0f && frame >= 132.0f) || (prev < 144.0f && frame >= 144.0f)
		           || (prev < 156.0f && frame >= 156.0f) || (prev < 168.0f && frame >= 168.0f) || (prev < 180.0f && frame >= 180.0f)
		           || (prev < 192.0f && frame >= 192.0f) || (prev < 204.0f && frame >= 204.0f) || (prev < 216.0f && frame >= 216.0f)
		           || (prev < 228.0f && frame >= 228.0f) || (prev < 240.0f && frame >= 240.0f) || (prev < 252.0f && frame >= 252.0f)
		           || (prev < 264.0f && frame >= 264.0f) || (prev < 276.0f && frame >= 276.0f)) {
			StartNodeEffect(object, "energy_ptcl_root", 0x6f, 0);
		}
	}
}

// kind 1037: the matrix and explosion particles
static void AnimEventPtclExp1(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))) {
		StartNodeEffect(object, "ptcl_matrix1", 0x6e, 0);
		StartNodeEffect(object, "ptcl_matrix2", 0x6e, 0);
	} else if (kind == 2 && ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))) {
		StartNodeEffect(object, "ptcl_electric", 0x75, 0);
	} else if (kind == 3 && ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))) {
		StartNodeEffect(object, "ptcl_exp1", 0x76, 0);
	} else if (kind == 4) {
		if ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f)) {
			StartNodeEffect(object, "ptcl_exp1", 0x77, 0);
			StartNodeEffect(object, "ptcl_exp1", 0x76, 0);
		} else if (prev < 10.0f && frame >= 10.0f) {
			StartNodeEffect(object, "ptcl_exp1", 0x77, 0);
			StartNodeEffect(object, "ptcl_exp1", 0x76, 0);
		} else if (prev < 20.0f && frame >= 20.0f) {
			StartNodeEffect(object, "ptcl_exp1", 0x77, 0);
			StartNodeEffect(object, "ptcl_exp1", 0x76, 0);
		} else if (prev < 30.0f && frame >= 30.0f) {
			StartNodeEffect(object, "ptcl_exp1", 0x77, 0);
			StartNodeEffect(object, "ptcl_exp1", 0x76, 0);
		} else if (prev < 40.0f && frame >= 40.0f) {
			StartNodeEffect(object, "ptcl_exp1", 0x77, 0);
			StartNodeEffect(object, "ptcl_exp1", 0x76, 0);
		} else if (prev < 50.0f && frame >= 50.0f) {
			StartNodeEffect(object, "ptcl_exp1", 0x77, 0);
			StartNodeEffect(object, "ptcl_exp1", 0x76, 0);
		}
	}
}

// kind 1038: the red effect, one per event kind
static void AnimEventRedPtcl(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "red_ptcl", 0x71, 0);
	} else if (kind == 2 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "red_ptcl", 0x72, 0);
	} else if (kind == 3 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "red_ptcl", 0x73, 0);
	} else if (kind == 4 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "red_ptcl", 0x74, 0);
	}
}

// kind 1082: the explosion's three phases on one node
static void AnimEventPtclExp02(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (frame == 0.0f || prev > frame) {
		StartNodeEffect(object, "ptcl_exp02", 0x9, 0);
		StartNodeEffect(object, "ptcl_exp02", 0x7, 0);
		StartNodeEffect(object, "ptcl_exp02", 0x8, 0);
	}
}

// kind 1122: the takeoff's seven stages
static void AnimEventTmTakeoff(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind != 1)
		return;
	if (frame == 0.0f || prev > frame) {
		StartNodeEffect(object, "fx_tm_takeoff1", 0x97, 0);
		StartNodeEffect(object, "fx_tm_takeoff2", 0x97, 0);
		StartNodeEffect(object, "fx_tm_takeoff3", 0x97, 0);
		StartNodeEffect(object, "fx_tm_takeoff4", 0x97, 0);
		StartNodeEffect(object, "fx_tm_takeoff5", 0x97, 0);
		StartNodeEffect(object, "fx_tm_takeoff6", 0x97, 0);
		StartNodeEffect(object, "fx_tm_takeoff7", 0x97, 0);
	}
}

// kind 1155: the laser shock's smoke and the robot's reaction effects
static void AnimEventLaserShock(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 1) {
		if (prev < 13.0f && frame >= 13.0f) {
			StartNodeEffect(object, "ptcl1_laser_shock_smoke1", 0xaa, 0);
		} else if (prev < 179.0f && frame >= 179.0f) {
			StartNodeEffect(object, "ptcl1_laser_shock_smoke1", 0xaa, 0);
		} else if (prev < 199.0f && frame >= 199.0f) {
			StartNodeEffect(object, "ptcl1_laser_shock_smoke1", 0xaa, 0);
		} else if (prev < 219.0f && frame >= 219.0f) {
			StartNodeEffect(object, "ptcl1_laser_shock_smoke1", 0xaa, 0);
		} else if (prev < 79.0f && frame >= 79.0f) {
			StartNodeEffect(object, "ptcl1_laser_energyfall1", 0x58, 0);
		}
	} else if (kind == 2 && prev < 17.0f && frame >= 17.0f) {
		StartNodeEffect(object, "fx_chibirobo2", 0xb8, 0);
		StartNodeEffect(object, "fx_chibirobo3", 0xb8, 0);
	} else if (kind == 3 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "fx_chibirobo_bright1", 0xb9, 0);
	} else if (kind == 4) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "fx_chibirobo_bright1", 0xba, 0);
		} else if ((prev < 144.0f && frame >= 144.0f) || prev > frame) {
			StartNodeEffect(object, "fx_chibirobo_spark1", 0xbb, 0);
		}
	} else if (kind == 5 && (frame == 0.0f || prev > frame)) {
		StartNodeEffect(object, "fx_chibirobo_bright1", 0xb7, 0);
	}
}

// kind 1161: the spheres' effect, stopped while the object is off
static void AnimEventSphere(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (!(object->mStatus.mFlags & 0x10000)) {
		if (kind == 0)
			fn_800A12F8((EffectInstance*)&gGame.mEvtPtcl, 0xbd, TRUE);
	} else if (kind == 1) {
		if (frame == 0.0f || prev > frame) {
			StartNodeEffect(object, "sphere10", 0xbd, 0);
			StartNodeEffect(object, "sphere11", 0xbd, 0);
			StartNodeEffect(object, "sphere12", 0xbd, 0);
			StartNodeEffect(object, "sphere13", 0xbd, 0);
			StartNodeEffect(object, "sphere14", 0xbd, 0);
			StartNodeEffect(object, "sphere15", 0xbd, 0);
		}
	}
}

// kind 1156: the deca robot's neck, socket and battery box effects
static void AnimEventDeca(XObj* object, s32 kind, f32 prev, f32 frame)
{
	if (kind == 2 && ((prev < 1.0f && frame >= 1.0f) || (prev > frame && frame >= 1.0f))) {
		StartNodeEffect(object, "fx_deca_neck1", 0xae, 0);
		StartNodeEffect(object, "deca_socket1", 0xaf, 0);
		StartNodeEffect(object, "deca_btrybox1", 0xaf, 0);
	} else if (kind == 3) {
		if (prev < 2.0f && frame >= 2.0f) {
			StartNodeEffect(object, "fx_deca_neck1", 0xae, 0);
			StartNodeEffect(object, "deca_btrybox1", 0xaf, 0);
		} else if (prev < 31.0f && frame >= 31.0f) {
			StartNodeEffect(object, "fx_deca_neck1", 0xae, 0);
			StartNodeEffect(object, "deca_socket1", 0xaf, 0);
			StartNodeEffect(object, "deca_btrybox1", 0xaf, 0);
		} else if (prev < 61.0f && frame >= 61.0f) {
			StartNodeEffect(object, "fx_deca_neck1", 0xae, 0);
			StartNodeEffect(object, "deca_socket1", 0xaf, 0);
		} else if (prev < 91.0f && frame >= 91.0f) {
			StartNodeEffect(object, "fx_deca_neck1", 0xae, 0);
			StartNodeEffect(object, "deca_socket1", 0xaf, 0);
		}
	}
}

// the kind's anim keyframe hook picker (name invented): switches on GetKind()
void XObj::AssignAnimEventCallback()
{
	switch (GetKind()) {
	case 302:
		mAnimEventCallback = AnimEventCyl295;
		break;
	case 397:
		mAnimEventCallback = AnimEventPtcl397;
		break;
	case 405:
		mAnimEventCallback = AnimEventKettle;
		break;
	case 406:
		mAnimEventCallback = AnimEventTeacup;
		break;
	case 424:
		mAnimEventCallback = AnimEventPtcl;
		break;
	case 428:
		mAnimEventCallback = AnimEventEyes;
		break;
	case 431:
		mAnimEventCallback = AnimEventBbNikki;
		break;
	case 435:
		mAnimEventCallback = AnimEventTompScare;
		break;
	case 486:
		mAnimEventCallback = AnimEventFan;
		break;
	case 614:
		mAnimEventCallback = AnimEventLeticWarp;
		break;
	case 626:
		mAnimEventCallback = AnimEventZactGicco;
		break;
	case 628:
		mAnimEventCallback = AnimEventZactFrog;
		break;
	case 629:
		mAnimEventCallback = AnimEventZactInjured;
		break;
	case 630:
		mAnimEventCallback = AnimEventPajamas;
		break;
	case 786:
		mAnimEventCallback = AnimEventFxPtcl;
		break;
	case 787:
		mAnimEventCallback = AnimEventWarpzone;
		break;
	case 832:
		mAnimEventCallback = AnimEventGhost;
		break;
	case 842:
		mAnimEventCallback = AnimEventCbDoor;
		break;
	case 849:
		mAnimEventCallback = AnimEventTorch849;
		break;
	case 854:
		mAnimEventCallback = AnimEventTorchPtcl;
		break;
	case 856:
		mAnimEventCallback = AnimEventWeldingTools;
		break;
	case 870:
		mAnimEventCallback = AnimEventObj30;
		break;
	case 881:
		mAnimEventCallback = AnimEventEyeShort;
		break;
	case 930:
		mAnimEventCallback = AnimEventGiccoTwinB01;
		break;
	case 931:
		mAnimEventCallback = AnimEventTb01;
		break;
	case 932:
		mAnimEventCallback = AnimEventGiccoTwinB03;
		break;
	case 934:
		mAnimEventCallback = AnimEventRain;
		break;
	case 939:
		mAnimEventCallback = AnimEventCatchACold;
		break;
	case 995:
		mAnimEventCallback = AnimEventSecond;
		break;
	case 1034:
		mAnimEventCallback = AnimEventPtcl01;
		break;
	case 1035:
		mAnimEventCallback = AnimEventPirateBoat;
		break;
	case 1036:
		mAnimEventCallback = AnimEventEnergyPtcl;
		break;
	case 1037:
		mAnimEventCallback = AnimEventPtclExp1;
		break;
	case 1038:
		mAnimEventCallback = AnimEventRedPtcl;
		break;
	case 1082:
		mAnimEventCallback = AnimEventPtclExp02;
		break;
	case 1122:
		mAnimEventCallback = AnimEventTmTakeoff;
		break;
	case 1155:
		mAnimEventCallback = AnimEventLaserShock;
		break;
	case 1156:
		mAnimEventCallback = AnimEventDeca;
		break;
	case 1161:
		mAnimEventCallback = AnimEventSphere;
		break;
	case 855:
	default:
		mAnimEventCallback = NULL;
	}
}

// the screen objects' pass (XObj2D, shared by Cursor and XObjDemo): they mirror
// unconditionally, so the flag only picks where the jitter happens - inside the
// base's own pass when it is set, here when it is clear
void XObj2D::ExecCallbackA(nw4r::g3d::ChrAnmResult* pResult, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
	if (pFuncObj->GetCallbackNodeID() == 0) {
		if (mStatus.mFlags & 0x800) {
			XObj::ExecCallbackA(pResult, mdl, pFuncObj);
		} else {
			CCamera* camera = gGame.GetScreenCamera();
			f32 bottom      = camera->mBottom;
			f32 top         = camera->mTop;
			s32 sign        = top < bottom ? -1 : 1;
			f32 scaleY      = mMoveScale.y;
			f32 scaleX      = mMoveScale.x;
			f32 scaleZ      = mMoveScale.z;
			f32 rotateY     = mMoveRotate.y;
			mMoveScale.x *= -1.0f;
			mMoveScale.y *= sign;
			mMoveScale.z *= -1.0f;
			mMoveRotate.y += PI;
			XObj::ExecCallbackA(pResult, mdl, pFuncObj);
			mMoveScale.y  = scaleY;
			mMoveScale.x  = scaleX;
			mMoveScale.z  = scaleZ;
			mMoveRotate.y = rotateY;
		}
	}
}
