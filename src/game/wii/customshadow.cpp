// the aim records (XObjScnCamInitRec) the player and the actors turn their heads with: init, target
// helpers and tracker (0x800C659C-0x800C6F60), then CustomShadow's ctor and draw
#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h" // the Wii MSL's out-of-line __fpclassifyf

#include "game/wii/cgame.h"
#include "game/wii/xobj.h"
#include "game/wii/xobjcamera.h"

#include "nw4r/math/math_arithmetic.h"
#include <math.h>

extern "C" void fn_800C659C(XObjScnCamInitRec* self, XObj* obj)
{
	self->m_08          = obj;
	self->mSnap[1]      = 0;
	self->mSnap[0]      = 0;
	self->mTargetObject = NULL;
	self->mTarget.x     = NAN;
	self->mCamera       = NULL;
	self->mPitch = self->mYaw = NAN;
	self->m_2C = self->m_30 = 0.0f;
	self->m_34 = self->m_38   = 0.0f;
	self->mRotation.mValue.x  = 0.0f;
	self->mRotation.mValue.y  = 0.0f;
	self->mRotation.mValue.z  = 0.0f;
	self->mRotation.mTarget.x = 0.0f;
	self->mRotation.mTarget.y = 0.0f;
	self->mRotation.mTarget.z = 0.0f;
	self->mRotation.mSpeed.x  = 0.0f;
	self->mRotation.mSpeed.y  = 0.0f;
	self->mRotation.mSpeed.z  = 0.0f;
}

// the head bone's world position, or the object's own position when the model has no
// "head_chn" node; the aim record it is handed is not read
extern "C" CVec fn_800C6608(XObjScnCamInitRec* rec, XObj* obj)
{
	if (obj->mObject.m_pScnMdl != NULL) {
		nw4r::g3d::ResNode node = obj->GetResNode("head_chn");
		if (node.IsValid()) {
			return obj->GetWorldPos(node);
		}
	}
	return *obj->GetPos();
}

extern "C" CVec fn_800C6CEC(XObjScnCamInitRec* rec, XObj* obj);

// NONMATCHING: the aim-angle helper the trackers below share: *outA gets the yaw from
// head to the tracked target, *outB the pitch. Target selection, fallback angles, wrapping
// and clamping match retail; the CVec temporary layout and FPR scheduling still differ.
extern "C" void fn_800C66C8(XObjScnCamInitRec* rec, Vec* head, Vec* rot, f32* outA, f32* outB)
{
	if (rec->mTargetObject != NULL) {
		const CVec* targetPos = rec->mTargetObject->GetPos();
		*outA                 = (f32)atan2(targetPos->x - head->x, targetPos->z - head->z) - rot->y;
		CVec at               = fn_800C6CEC(rec, rec->mTargetObject);
		if (at.y == rec->mTargetObject->GetPos()->y) {
			at.y = head->y;
		}
		f32 dz    = at.z - head->z;
		f32 dx    = at.x - head->x;
		f32 dy    = at.y - head->y;
		f32 pitch = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
		*outB     = dy < 0.0f ? HALF_PI - pitch : pitch - HALF_PI;
	} else if (__fpclassifyf(rec->mTarget.x) != FP_NAN) {
		*outA     = (f32)atan2(rec->mTarget.x - head->x, rec->mTarget.z - head->z) - rot->y;
		CVec at   = rec->mTarget;
		f32 dz    = at.z - head->z;
		f32 dx    = at.x - head->x;
		f32 dy    = at.y - head->y;
		f32 pitch = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
		*outB     = dy < 0.0f ? HALF_PI - pitch : pitch - HALF_PI;
	} else if (rec->mCamera != NULL) {
		*outA     = (f32)atan2(rec->mCamera->mView.mEye.x - head->x, rec->mCamera->mView.mEye.z - head->z) - rot->y;
		CVec at   = rec->mCamera->mView.mEye;
		f32 dz    = at.z - head->z;
		f32 dx    = at.x - head->x;
		f32 dy    = at.y - head->y;
		f32 pitch = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
		*outB     = dy < 0.0f ? HALF_PI - pitch : pitch - HALF_PI;
	} else {
		*outA = __fpclassifyf(rec->mYaw) != FP_NAN ? rec->mYaw : 0.0f;
		*outB = __fpclassifyf(rec->mPitch) != FP_NAN ? rec->mPitch : 0.0f;
	}
	if (rec->m_30 > 0.0f) {
		f32 angle = WrapAngle(*outA);
		if (angle > PI) {
			angle -= TWO_PI;
		}
		if (angle > rec->m_30) {
			angle = rec->m_30;
		} else if (angle < -rec->m_30) {
			angle = -rec->m_30;
		}
		*outA = angle;
	}
	if (rec->m_2C > 0.0f) {
		f32 angle = WrapAngle(*outB);
		if (angle > PI) {
			angle -= TWO_PI;
		}
		if (angle > rec->m_2C) {
			angle = rec->m_2C;
		} else if (angle < -rec->m_2C) {
			angle = -rec->m_2C;
		}
		*outB = angle;
	}
}

extern "C" CVec fn_800C6CEC(XObjScnCamInitRec* rec, XObj* obj)
{
	return fn_800C6608(rec, obj);
}

// per-frame yaw/pitch tracker: re-aims mRotation.mTarget.x/.y at the target, then eases
// mRotation.mValue.x/.y toward them by mRotation.mSpeed.x/.y * frames, or snaps when the counter protocol runs
extern "C" void fn_800C6CF0(XObjScnCamInitRec* rec, u32 frames)
{
	CVec head = fn_800C6CEC(rec, rec->m_08);
	CVec rot  = rec->m_08->mMoveRotate;
	f32 outB;
	f32 outA;
	fn_800C66C8(rec, &head, &rot, &outA, &outB);
	rec->mRotation.mTarget.y = outA + rec->m_38;
	rec->mRotation.mTarget.x = outB + rec->m_34;
	f32* cur                 = &rec->mRotation.mValue.x;
	f32* target              = &rec->mRotation.mTarget.x;
	f32* speed               = &rec->mRotation.mSpeed.x;
	for (int i = 0; i < 2; i++) {
		*cur     = WrapAngle(*cur);
		*target  = WrapAngle(*target);
		f32 diff = nw4r::math::FAbs(*target - *cur);
		if (diff > 0.0f) {
			if (diff >= TWO_PI) {
				diff -= TWO_PI;
			}
			if (diff > PI) {
				if (*target < *cur) {
					*target += TWO_PI;
				} else {
					*target -= TWO_PI;
				}
			}
		}
		if (diff >= 0.001f) {
			*speed = 0.1f * nw4r::math::FAbs(*target - *cur);
			if (*speed < 0.01f) {
				*speed = 0.01f;
			}
			if (*cur < *target) {
				*cur += *speed * (f32)frames;
				if (*cur > *target) {
					*cur = *target;
				}
			} else if (*cur > *target) {
				*cur -= *speed * (f32)frames;
				if (*cur < *target) {
					*cur = *target;
				}
			}
		} else {
			if (rec->mSnap[i] > 0) {
				if (rec->mSnap[i] == 2) {
					rec->mSnap[i] = 0;
				} else {
					rec->mSnap[i] = -rec->mSnap[i];
				}
			}
			*speed = 0.0f;
			*cur   = *target;
		}
		cur++;
		target++;
		speed++;
	}
}

/**
 * @note Address: 0x800C6F60
 * @note Size: 0x1D0
 */
CustomShadow::CustomShadow()
{
	mCenter.x = 0.0f;
	mCenter.z = 0.0f;
	mCenter.y = 0.0f;
	for (int i = 0; i < 33; i++) {
		mCircle[i].x = (f32)cos(i * 0.19634955f);
		mCircle[i].z = (f32)sin(i * 0.19634955f);
		mCircle[i].y = 0.0f;
	}
	for (int i = 0; i < 33; i++) {
		mRing[2 * i].x     = (f32)cos(i * 0.19634955f);
		mRing[2 * i].z     = (f32)sin(i * 0.19634955f);
		mRing[2 * i].y     = 0.0f;
		mRing[2 * i + 1].x = (f32)cos(i * 0.19634955f) * 2.0f;
		mRing[2 * i + 1].z = (f32)sin(i * 0.19634955f) * 2.0f;
		mRing[2 * i + 1].y = 0.0f;
		mColors[2 * i + 1] = i;
	}
}

/**
 * @note Address: 0x800C7130
 * @note Size: 0x20C
 */
void CustomShadow::Draw(Vec pos, Vec scale, u32 alpha)
{
	Mtx trans;
	Mtx scaleM;
	Mtx mtx;
	PSMTXTrans(trans, pos.x, pos.y, pos.z);
	PSMTXScale(scaleM, scale.x, scale.y, scale.z);
	PSMTXConcat(trans, scaleM, mtx);
	PSMTXMultVecArray(mtx, &mCenter, mFan, 34);
	DrawGsTrianglePrimitive(&gGame.mGs, GX_TRIANGLEFAN, gGame.mGs.mCamera->mViewMtx, mFan, alpha, 34);
	for (int i = 0; i < 33; i++) {
		mColors[i * 2] = alpha;
	}
	PSMTXMultVecArray(mtx, mRing, mRingTransformed, 66);
	DrawGsColoredTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, mRingTransformed, mColors, 66);
}
