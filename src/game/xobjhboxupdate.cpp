#include "game/xobjhbox.h"
#include "game/cgame.h"
#include "game/cjobjinlineattach.h"
#include "game/cparticle.h"
#include "game/cprimitive.h"
#include "game/csound.h"
#include "game/globals.h"
#include "game/gmath.h"
#include "game/stagedata.h"
#include <stdlib.h>

extern "C" {
extern const Vec lbl_8020A930;
extern const s32 lbl_80660250, lbl_80660254;
extern const s32 lbl_80660258, lbl_8066025C;
}

namespace {
const u64 USE_FULL_ROTATION = 0x1000000000000000ULL;
const u64 OPEN_REQUESTED    = 0x2000000000000000ULL;
const u64 SHRINK_ON_PICKUP  = 0x4000000000000000ULL;
const u64 DRAW_PART         = 0x10000ULL;

inline void PlayAnimation(XObj& object, s32 id)
{
	object.SetAnim(id, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
}

inline bool AnimationFinished(const HSD_AObj* animation)
{
	return animation != NULL && (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED));
}
} // namespace

// XObjHBox::vfA4
/**
 * @note Address: 0x800DFFD4
 * @note Size: 0xF6C (US)
 */
extern "C" void fn_800DFFD4(XObjHBox* box, u32 frames)
{
	fn_80090ED4(box, frames);
	if (box->mStatus.mFlags & USE_FULL_ROTATION) {
		Mtx translation, scale, yaw, pitch, roll, matrix;
		PSMTXTrans(translation, box->mMoveTranslate.x, box->mMoveTranslate.y, box->mMoveTranslate.z);
		PSMTXScale(scale, box->mMoveScale.x, box->mMoveScale.y, box->mMoveScale.z);
		PSMTXRotRad(yaw, 'y', box->mMoveRotate.y);
		PSMTXRotRad(pitch, 'x', box->mMoveRotate.x);
		PSMTXRotRad(roll, 'z', box->mMoveRotate.z);
		PSMTXConcat(translation, yaw, matrix);
		PSMTXConcat(matrix, roll, matrix);
		PSMTXConcat(matrix, pitch, matrix);
		PSMTXConcat(matrix, scale, matrix);
		HSD_JObjCopyMtx(box->mJObj, matrix);
	}

	XObj& part  = box->mPart.mObj;
	CGame& game = lbl_8025C400;
	if (box->mStatus.mFlags & OPEN_REQUESTED) {
		box->mStatus.mFlags &= ~OPEN_REQUESTED;
		HSD_JObjClearMtxFlags(box->mJObj);
		box->mPart.mSfx = fn_8001E904(reinterpret_cast<CSound*>(&game.mSound), 0x122, 255);
		PlayAnimation(*box, 1);
		box->mRing = 1.0f;

		// The opening animation starts with the box level, retaining its yaw.
		Mtx translation, yaw, scale, matrix;
		PSMTXTrans(translation, box->mMoveTranslate.x, box->mMoveTranslate.y, box->mMoveTranslate.z);
		PSMTXRotRad(yaw, 'y', box->mMoveRotate.y);
		PSMTXScale(scale, box->mMoveScale.x, box->mMoveScale.y, box->mMoveScale.z);
		PSMTXConcat(translation, yaw, matrix);
		PSMTXConcat(matrix, scale, matrix);
		HSD_JObjCopyMtx(box->mJObj, matrix);

		part.mStatus.mFlags |= DRAW_PART;
		PlayAnimation(part, 2);
		part.SetPos(box->mMoveTranslate, 0);
		part.SetRotationY(DEG2RAD * (rand() % 360), 0);
		reinterpret_cast<CParticle*>(game.mParticle)->CreateSRT(0x10021, 1, box->mMoveTranslate, box->mMoveScale, lbl_8020A930, FALSE);

		// The part's resource supplies the box's new collision floors.
		box->mFloors                 = reinterpret_cast<XObjFloor*>(GetGlobalTextEntry(part.mCoord._00->_00));
		box->_250[1]                 = 0;
		box->_250[0]                 = 0;
		const UnkStageObj* placement = box->mCoord._00;
		const s32 placementIndex     = placement - GetStagePlacementByIndex(0);
		if (placementIndex > 0)
			box->_80C = reinterpret_cast<u32>(GetStageScriptByIndex(placementIndex));
	} else if (box->mAnimId == 1) {
		if (AnimationFinished(GetAObj(box->mJObj)))
			PlayAnimation(*box, 3);
	} else if (box->mAnimId == 3) {
		if (AnimationFinished(GetAObj(box->mJObj)))
			HSD_JObjSetFlagsAll(box->mJObj, HIDDEN);
	}

	if (box->mRing > 0.0f) {
		box->mRing -= 0.04f;
		if (box->mRing <= 0.0f)
			box->mRing = 0.0f;
	}

	if (part.mStatus.mFlags & SHRINK_ON_PICKUP)
		return;
	part.vfA4(frames);
	const s32 partAnim = part.mAnimId;
	if (partAnim > 1) {
		// The collision object follows the position and heading of the animated part.
		const s32 followPath[] = { lbl_80660250, lbl_80660254 };
		CJObj joint(FindJointByPath(part.mJObj, followPath, 2));
		const Vec position = GetJointPosition(joint.mJObj);
		Vec rotation;
		HSD_MtxGetRotation(HSD_JObjGetMtxPtr(joint.mJObj), &rotation);
		box->SetPos(position, 0);
		box->SetRotationY(rotation.y, 0);
	}

	if (AnimationFinished(GetAObj(part.mJObj))) {
		switch (partAnim) {
		case 2:
		case 3:
			PlayAnimation(part, partAnim + 1);
			break;
		case 4:
			PlayAnimation(part, 5);
			reinterpret_cast<CParticle*>(game.mParticle)->CreateSRT(0x1002B, 1, box->mMoveTranslate, box->mMoveScale, lbl_8020A930, FALSE);
			break;
		case 5:
			PlayAnimation(part, 6);
			box->mPart.mHit = 1.0f;
			box->mStatus.mFlags |= SHRINK_ON_PICKUP;
			break;
		}
	}

	if (box->mStatus.mFlags & SHRINK_ON_PICKUP) {
		part.SetAnimRate(0.0f, JOBJ_MASK | MOBJ_MASK | POBJ_MASK | TOBJ_MASK);
		box->mPart.mHit -= 0.04f * frames;
		if (box->mPart.mHit <= 0.0f) {
			box->mPart.mHit = 0.0f;
			box->Release();
		} else {
			const s32 shrinkPath[] = { lbl_80660258, lbl_8066025C };
			CJObj joint(FindJointByPath(part.mJObj, shrinkPath, 2));
			Vec scale;
			HSD_JObjGetScale(joint.mJObj, &scale);
			PSVECScale(&scale, &scale, 1.12f * box->mPart.mHit);
			joint.SetScale(scale, 0);
			box->SetScale(scale, 0);
		}
	}
}
