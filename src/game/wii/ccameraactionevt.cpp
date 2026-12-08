#include "game/wii/ccameraaction.h"
#include "game/wii/cgame.h"
// the Wii build times the interpolators off its own refresh counter
extern s32 gRefreshRate;
#undef FRAME_TIME
#define FRAME_TIME (1.0f / gRefreshRate)
#include "game/gmath.h"
#include "game/wii/cvec.h"
#include "game/wii/xobjchr.h"
extern "C" {
#include <dolphin/os.h>
}

// these come out in reverse, deferred inlining

/**
 * @note Address: 0x80161458
 * @note Size: 0x94
 */
void CCameraActionEvt::Init()
{
	mEyeInterps[0]      = &mEyeLinear; // slot 0 linear, 1 ease-in-out, 2 ease-out
	mEyeInterps[1]      = &mEyeEaseInOut;
	mEyeInterps[2]      = &mEyeEaseOut;
	mInterestInterps[0] = &mInterestLinear;
	mInterestInterps[1] = &mInterestEaseInOut;
	mInterestInterps[2] = &mInterestEaseOut;
	mFovInterps[0]      = &mFovLinear;
	mFovInterps[1]      = &mFovEaseInOut;
	mFovInterps[2]      = &mFovEaseOut;
	mDistanceInterps[0] = &mDistanceLinear;
	mDistanceInterps[1] = &mDistanceEaseInOut;
	mDistanceInterps[2] = &mDistanceEaseOut;
	mAngleInterps[0]    = &mAngleLinear;
	mAngleInterps[1]    = &mAngleEaseInOut;
	mAngleInterps[2]    = &mAngleEaseOut;
	mTarget             = NULL;
}

/**
 * @note Address: 0x801614EC
 * @note Size: 0xD4
 */
void CCameraActionEvt::SetCamera(CCamera* camera)
{
	SetEye(camera->mView.mEye);
	SetInterest(camera->mView.mInterest);
	SetDistance(camera->mView.mDistance);
	SetFov(camera->mFov);
	SetAngle(camera->mView.mAngle);
	mCameraFlags = 0;
	mAxes.mFlags &= ~7;
	mTarget         = NULL;
	mEyeInterp      = NULL;
	mInterestInterp = NULL;
	mDistanceInterp = NULL;
	mFovInterp      = NULL;
	mAngleInterp    = NULL;
}

/**
 * @note Address: 0x801615C0
 * @note Size: 0x300
 */
void CCameraActionEvt::Update(u32 step)
{
	if (mEyeInterp != NULL) {
		if (!mEyeInterp->Update(step, FRAME_TIME)) {
			SetEye(mEyeInterp->Get());
		} else {
			mEyeInterp = NULL;
		}
	}
	if (mInterestInterp != NULL) {
		if (!mInterestInterp->Update(step, FRAME_TIME)) {
			SetInterest(mInterestInterp->Get());
		} else {
			mInterestInterp = NULL;
		}
	} else if (mTarget != NULL) { // no interp: keep tracking the target
		SetInterest(((XObjChr*)mTarget)->GetCameraTarget());
	}
	if (mDistanceInterp != NULL) {
		if (!mDistanceInterp->Update(step, FRAME_TIME)) {
			SetDistance(mDistanceInterp->Get());
		} else {
			mDistanceInterp = NULL;
		}
	}
	if (mFovInterp != NULL) {
		if (!mFovInterp->Update(step, FRAME_TIME)) {
			SetFov(mFovInterp->Get());
		} else {
			mFovInterp = NULL;
		}
	}
	if (mAngleInterp != NULL) {
		if (!mAngleInterp->Update(step, FRAME_TIME)) {
			SetAngle(mAngleInterp->Get());
		} else {
			mAngleInterp = NULL;
		}
	}
}

/**
 * @note Address: 0x801618C0
 * @note Size: 0xB8
 */
void CCameraActionEvt::SetEye_Interp(s32 mode, Vec eye, f32 time)
{
	if (mode == 3 || time <= 0.0f) { // mode 3 or no time means snap
		mEyeInterp = NULL;
		SetEye(eye);
		return;
	}
	mEyeInterp = mEyeInterps[mode];
	if (mEyeInterp != NULL) {
		mEyeInterp->Start(mEye, eye, time);
	}
}

/**
 * @note Address: 0x80161978
 * @note Size: 0x128
 */
void CCameraActionEvt::SetInterest_Interp(s32 mode, XObj* target, f32 time)
{
	if (target == NULL) {
		return;
	}
	mTarget = target;
	// the Wii player's focus point, XObj::GetCameraTarget on GameCube
	SetInterest_Interp(mode, ((XObjChr*)mTarget)->GetCameraTarget(), time);
}

/**
 * @note Address: 0x80161AA0
 * @note Size: 0xB8
 */
void CCameraActionEvt::SetInterest_Interp(s32 mode, Vec interest, f32 time)
{
	if (mode == 3 || time <= 0.0f) {
		mInterestInterp = NULL;
		SetInterest(interest);
		return;
	}
	mInterestInterp = mInterestInterps[mode];
	if (mInterestInterp != NULL) {
		mInterestInterp->Start(mInterest, interest, time);
	}
}

/**
 * @note Address: 0x80161B58
 * @note Size: 0x74
 */
void CCameraActionEvt::SetFov_Interp(s32 mode, f32 fov, f32 time)
{
	if (mode == 3 || time <= 0.0f) {
		mFovInterp = NULL;
		SetFov(fov);
		return;
	}
	mFovInterp = mFovInterps[mode];
	if (mFovInterp != NULL) {
		mFovInterp->Start(mFov, fov, time);
	}
}

// Both retails skip equal angles and subtract a full turn if diff >= TWO_PI
// (GGTE01 0x80142FC0/0x80142FDC, R24J01 0x80161D84/0x80161D90), which the GameCube source omits
static inline void TurnShortWay(f32& to, f32& from)
{
	from = WrapAngle(from);
	to   = WrapAngle(to);
	if (to != from) {
		f32 diff = nw4r::math::FAbs(to - from);
		if (diff >= TWO_PI) {
			diff -= TWO_PI;
		}
		if (diff > PI) {
			if (to < from) {
				to = TWO_PI + to;
			} else {
				to = to - TWO_PI;
			}
		}
	}
}

// NONMATCHING: retail adds a relative angle in paired singles, loads a copied angle's x into f0 and z into f3
// (this build the other way round), and holds the wrapped from/to angles in registers across each turn check
/**
 * @note Address: 0x80161BCC
 * @note Size: 0x430
 */
void CCameraActionEvt::SetAngle_Interp(s32 mode, Vec angle, u32 axes, u32 type, BOOL relative, f32 time)
{
	CVec dest;
	CVec from;

	if (type == 1) {
		mCameraFlags = 0x20012;
	} else if (type == 2) {
		mCameraFlags = 0x20011;
	}
	if (relative) { // relative angles add to the current ones
		dest = mAngle;
		dest += angle;
	}
	if (!relative) {
		dest.Set(Vec(angle)); // Wii assigns through Set() off a Vec copy of the arg
	}

	mAxes.mFlags &= ~7;
	mAxes.mFlags |= axes;
	Vec to = mAngle;
	if (mAxes.mFlags & 1) {
		to.x = dest.x;
	}
	if (mAxes.mFlags & 2) {
		to.y = dest.y;
	}
	if (mAxes.mFlags & 4) {
		to.z         = dest.z;
		mCameraFlags = 0x40010;
	}

	from = mAngle;
	TurnShortWay(to.x, from.x);
	TurnShortWay(to.y, from.y);
	TurnShortWay(to.z, from.z);

	if (mode == 3 || time <= 0.0f) {
		mAngleInterp = NULL;
		SetAngle(to);
		return;
	}
	mAngleInterp = mAngleInterps[mode];
	if (mAngleInterp != NULL) {
		mAngleInterp->Start(from, to, time);
	}
}
