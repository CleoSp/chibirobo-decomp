#include "game/xchr.h"
#include "game/cgame.h"
#include "game/csound.h"
#include "game/globals.h"
#include "game/gmath.h"
#include "game/video.h"

extern "C" {
#include <dolphin/mtx/vec.h>
#include <sysdolphin/controller.h>

void fn_800D58E4(XObjRadar* object, f32 angle);
void fn_800D5C58(XObjRadar* object, f32 angle);
CVec fn_800D5F94(CJObj* object);
void fn_800D6340(XObjRadar* object);
void fn_800D6344(XObjRadar* object);
void fn_800D6418(XObjRadar* object);
}

enum RadarSound {
	RADAR_LOCKED    = 0x43,
	RADAR_SCAN      = 0x44,
	RADAR_BEEP_FAR  = 0x18C,
	RADAR_BEEP_MID  = 0x18D,
	RADAR_BEEP_NEAR = 0x18E,
};

static inline void StopRadarBeep(s32 effect)
{
	if (fn_8001E6C8((CSound*)&lbl_8025C400.mSound, effect)) {
		fn_8001E660((CSound*)&lbl_8025C400.mSound, effect);
	}
}

static inline void StopRadarBeeps()
{
	StopRadarBeep(RADAR_BEEP_NEAR);
	StopRadarBeep(RADAR_BEEP_MID);
	StopRadarBeep(RADAR_BEEP_FAR);
}

static inline CVec RadarTargetCenter(XObj* target)
{
	Vec offset = { 0.0f, target->vf114() / 2.0f, 0.0f };
	return target->mMoveTranslate + offset;
}

static inline f32 RadarPitch(const Vec& origin, const Vec& center)
{
	f32 dx        = center.x - origin.x;
	f32 dy        = center.y - origin.y;
	f32 dz        = center.z - origin.z;
	f32 elevation = (f32)atan2(sqrtf(dx * dx + dz * dz), sqrtf(dy * dy));
	return dy < 0.0f ? HALF_PI - elevation : elevation - HALF_PI;
}

static inline void StepRadarPitch(XActRadar::AimAxis& pitch, f32 rate, u32 frames, bool clamp)
{
	if (pitch.mAngle < pitch.mTarget) {
		pitch.mAngle += rate * frames;
		if (pitch.mAngle >= pitch.mTarget) {
			if (clamp) {
				pitch.mAngle = pitch.mTarget;
			}
			pitch.mReached = 1.0f;
		}
	} else if (pitch.mAngle > pitch.mTarget) {
		pitch.mAngle -= rate * frames;
		if (pitch.mAngle <= pitch.mTarget) {
			if (clamp) {
				pitch.mAngle = pitch.mTarget;
			}
			pitch.mReached = 1.0f;
		}
	} else {
		pitch.mReached = 1.0f;
	}
}

/**
 * @note Address: 0x800BE930
 * @note Size: 0x12D4
 */
extern "C" void fn_800BE930(XActRadar* action, s32 animationId, const HSD_AObj* animation, u32 frames, f32, f32)
{
	XObjChr* player           = action->mOwner;
	XObjRadar* radar          = &player->mRadarObj;
	XActRadar::AimAxis& yaw   = action->mYaw;
	XActRadar::AimAxis& pitch = action->mPitch;

	switch (action->mState) {
	case XActRadar::OPEN:
	case XActRadar::CLOSE: {
		bool opening      = action->mState == XActRadar::OPEN;
		s32 requestedAnim = opening ? 0x879 : 0x87A;
		if (animationId != requestedAnim) {
			player->SetAnim(requestedAnim, opening, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			if (opening) {
				fn_800D6418(radar);
			} else {
				fn_800D6344(radar);
			}
		} else if (animation->flags & (AOBJ_REWINDED | AOBJ_NO_ANIM)) {
			player->SetAnim(0x11, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
			player->_A2C        = 3;
			action->mState      = XActRadar::IDLE;
			action->mScanTarget = NULL;
			yaw.mAngle = yaw.mTarget = yaw.mReached = 0.0f;
			pitch.mAngle = pitch.mTarget = pitch.mReached = 0.0f;
			StopRadarBeeps();
		}
		break;
	}

	case XActRadar::START_SCAN:
		player->SetAnim(0x11, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		player->_A2C = 3;
		fn_800D6340(radar);
		action->mState      = XActRadar::SWEEP;
		action->mScanTarget = fn_800BE738(action);
		if (lbl_8025C400.mPadOne[0].mButton & HSD_PAD_DPADUP) {
			action->mScanTarget = NULL;
		}
		yaw.mTarget   = TWO_PI + yaw.mAngle;
		yaw.mReached  = 0.0f;
		pitch.mTarget = pitch.mReached = 0.0f;
		fn_8001E904((CSound*)&lbl_8025C400.mSound, RADAR_SCAN, 255);
		StopRadarBeeps();
		break;

	case XActRadar::SWEEP:
		if (yaw.mReached == 0.0f) {
			yaw.mAngle += (TWO_PI / FRAME_RATE) * frames;
			if (yaw.mAngle >= yaw.mTarget) {
				yaw.mAngle   = WrapAngle(yaw.mAngle);
				XObj* target = action->mScanTarget;
				if (target != NULL) {
					f32 dx      = target->mMoveTranslate.x - player->mMoveTranslate.x;
					f32 dz      = target->mMoveTranslate.z - player->mMoveTranslate.z;
					yaw.mTarget = WrapAngle((f32)atan2(dx, dz) - player->mMoveRotate.y);
				} else {
					yaw.mTarget = TWO_PI;
				}
				if (yaw.mTarget < yaw.mAngle) {
					yaw.mTarget += TWO_PI;
				}
				yaw.mReached = 1.0f;
			}
			fn_800D5C58(radar, yaw.mAngle);
		}
		if (pitch.mReached == 0.0f) {
			StepRadarPitch(pitch, 3.0f * DEG2RAD, frames, false);
			if (pitch.mReached != 0.0f) {
				if (action->mScanTarget != NULL) {
					CVec origin   = fn_800D5F94(radar);
					CVec center   = RadarTargetCenter(action->mScanTarget);
					pitch.mTarget = RadarPitch(origin, center);
				} else {
					pitch.mTarget = 0.0f;
				}
			}
			fn_800D58E4(radar, pitch.mAngle);
		}
		if (yaw.mReached != 0.0f && pitch.mReached != 0.0f) {
			action->mState = XActRadar::FINISH_AIM;
			yaw.mReached = pitch.mReached = 0.0f;
		}
		break;

	case XActRadar::FINISH_AIM:
		if (yaw.mReached == 0.0f) {
			yaw.mAngle += (TWO_PI / FRAME_RATE) * frames;
			if (yaw.mAngle >= yaw.mTarget) {
				yaw.mAngle   = yaw.mTarget;
				yaw.mReached = 1.0f;
			}
			fn_800D5C58(radar, yaw.mAngle);
		}
		if (pitch.mReached == 0.0f) {
			StepRadarPitch(pitch, DEG2RAD, frames, true);
			fn_800D58E4(radar, pitch.mAngle);
		}
		if (yaw.mReached != 0.0f && pitch.mReached != 0.0f) {
			action->mState = XActRadar::IDLE;
			if (action->mScanTarget != NULL) {
				fn_8001E904((CSound*)&lbl_8025C400.mSound, RADAR_LOCKED, 255);
			}
		}
		break;

	case XActRadar::IDLE:
		if (action->mScanTarget != NULL) {
			u64 flags = action->mScanTarget->mStatus.mFlags;
			if (!(flags & 1ULL) || !(flags & 0x10000ULL) || (flags & 0x4000000000000000ULL)) {
				action->mScanTarget = NULL;
				yaw.mTarget         = TWO_PI;
				StopRadarBeeps();
				action->mState = XActRadar::FINISH_AIM;
			} else {
				CVec origin = fn_800D5F94(radar);
				CVec center = RadarTargetCenter(action->mScanTarget);
				f32 dx      = center.x - origin.x;
				f32 dz      = center.z - origin.z;
				yaw.mAngle  = WrapAngle((f32)atan2(dx, dz) - player->mMoveRotate.y);
				fn_800D5C58(radar, yaw.mAngle);
				pitch.mAngle = RadarPitch(origin, center);
				fn_800D58E4(radar, pitch.mAngle);
			}
		}
		break;
	}

	XObj* target = action->mScanTarget;
	if (target == NULL) {
		action->mDistance = NAN;
		return;
	}

	CVec playerPos    = player->mMoveTranslate;
	CVec targetPos    = target->mMoveTranslate;
	f32 distance      = PSVECDistance(&playerPos, &targetPos);
	f32 targetRadius  = target->vf110();
	action->mDistance = distance - (player->vf110() + targetRadius);
	if (action->mDistance < 0.0f) {
		action->mDistance = 0.0f;
	}

	if (action->mState == XActRadar::IDLE) {
		if (action->mDistance < (s32)GetRadarParameter(0) / 100.0f) {
			if (!fn_8001E6C8((CSound*)&lbl_8025C400.mSound, RADAR_BEEP_NEAR)) {
				fn_8001E904((CSound*)&lbl_8025C400.mSound, RADAR_BEEP_NEAR, 255);
				fn_80023D74(&action->mColor[0], 255, 150, 150, 0, 0.5f);
				fn_80023D74(&action->mColor[1], 255, 50, 50, 0, 0.5f);
			}
			StopRadarBeep(RADAR_BEEP_MID);
			StopRadarBeep(RADAR_BEEP_FAR);
		} else if (action->mDistance < (s32)GetRadarParameter(1) / 100.0f) {
			StopRadarBeep(RADAR_BEEP_NEAR);
			if (!fn_8001E6C8((CSound*)&lbl_8025C400.mSound, RADAR_BEEP_MID)) {
				fn_8001E904((CSound*)&lbl_8025C400.mSound, RADAR_BEEP_MID, 255);
				fn_80023D74(&action->mColor[0], 255, 255, 150, 0, 0.5f);
				fn_80023D74(&action->mColor[1], 255, 255, 50, 0, 0.5f);
			}
			StopRadarBeep(RADAR_BEEP_FAR);
		} else {
			StopRadarBeep(RADAR_BEEP_NEAR);
			StopRadarBeep(RADAR_BEEP_MID);
			if (!fn_8001E6C8((CSound*)&lbl_8025C400.mSound, RADAR_BEEP_FAR)) {
				fn_8001E904((CSound*)&lbl_8025C400.mSound, RADAR_BEEP_FAR, 255);
				fn_80023D74(&action->mColor[0], 150, 150, 255, 0, 0.5f);
				fn_80023D74(&action->mColor[1], 50, 50, 255, 0, 0.5f);
			}
		}
	}
	fn_80023B38(&action->mColor[0], frames);
	fn_80023B38(&action->mColor[1], frames);
}
