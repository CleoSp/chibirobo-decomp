#include "game/xobjleticker.h"
#include "game/ccameraaction.h"
#include "game/cgame.h"
#include "game/cmotioncontrolcamera.h"
#include "game/cparticle.h"
#include "game/gmath.h"
#include "game/xchr.h"

extern "C" {
#include <dolphin/os.h>
#include <sysdolphin/controller.h>

u8 fn_800E260C(XObjLeticker* leticker, f32 heading);
u8 fn_800E29B8(XObjLeticker* leticker, f32 heading);
extern s32 lbl_80660260;
extern s32 lbl_80660264;
#if !defined(VERSION_PAL)
extern const char lbl_8020AA7C[];
extern const char lbl_8020AA8C[];
extern const char lbl_8020AABC[];
extern const char lbl_8020AAE0[];
#endif
}

extern CCameraActionLeticker lbl_8037E3EC;

namespace {
enum LetickerCommand {
	LETICKER_SET_LINKS    = 0,
	LETICKER_SET_POSE     = 1,
	LETICKER_SET_PARTICLE = 2,
	LETICKER_QUERY        = 3,
	LETICKER_CONFIGURE    = 4,
	LETICKER_RIDE_COMMAND = 5,
};

const u64 DRAW_OBJECT       = 0x10000ULL;
const u32 LETICKER_PARTICLE = 165;
const f32 SCRIPT_SCALE      = 100.0f;

inline s32 GetFacingQuadrant(f32 heading)
{
	if ((f32)cos(DEG2RAD * 45.0f) <= (f32)cos(heading)) {
		return 0;
	}
	if ((f32)cos(heading) <= (f32)cos(DEG2RAD * 225.0f)) {
		return 2;
	}
	return 0.0f < (f32)sin(heading) ? 1 : 3;
}

inline void PlayAnimation(XObj* object, s32 id)
{
	object->SetAnim(id, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
}

inline void SetCameraTargetFromPosition(XObjLeticker* leticker)
{
	const CObjVec& position   = leticker->mMoveTranslate;
	leticker->mCameraTarget.x = position.x;
	leticker->mCameraTarget.y = position.y;
	leticker->mCameraTarget.z = position.z;
}

inline void StartCrankCamera(XObjLeticker* leticker)
{
	CCameraActionLeticker& camera = lbl_8037E3EC;
	((CMotionControlCamera*)lbl_8025C400.mCamera)->PushAction(&camera);
	camera.mTarget = &leticker->mCameraTarget;
	if (!leticker->mCameraBounded) {
		return;
	}
	camera.mBounded = true;
	camera.mMinX    = leticker->mCameraMinX;
	camera.mMaxX    = leticker->mCameraMaxX;
	camera.mMinZ    = leticker->mCameraMinZ;
	camera.mMaxZ    = leticker->mCameraMaxZ;
	for (s32 i = 0; i < 4; ++i) {
		if (!camera.mBounded) {
			break;
		}
		Vec eye;
		camera.CalcEye(&eye, camera.mAngle);
#if !defined(VERSION_PAL)
		OSReport(lbl_8020AA7C, eye.x, eye.z);
#endif
		if (eye.x < camera.mMinX || camera.mMaxX < eye.x || eye.z < camera.mMinZ || camera.mMaxZ < eye.z) {
#if !defined(VERSION_PAL)
			OSReport(lbl_8020AA8C, eye.x, eye.z, (s32)(RAD2DEG * camera.mTurnTo));
#endif
			camera.mAngle += HALF_PI;
			camera.mTurnTo = camera.mAngle;
		} else {
			break;
		}
	}
}

inline void PlayStackStop(XObjLeticker* leticker)
{
	CGame& game  = lbl_8025C400;
	XObj* linked = game.GetObject(leticker->mLinked[1]);
	fn_8001E904((CSound*)&game.mSound, 401, 255);
	leticker->vf12C(1, 255, 0, 0, 0.5f);
	PlayAnimation(leticker, 4);
	PlayAnimation(linked, 1);
	linked->mAnmQueue.Add(0, 0, 100);
	leticker->mTurnFrames = 30;
	leticker->mStackStop  = 1;
}
} // namespace

/**
 * @note Address: 0x800E322C
 * @note Size: 0x8C4
 */
extern "C" BOOL ReceivePlugPower__12XObjLetickerFf(XObjLeticker* leticker, f32 power)
{
	CGame& game = lbl_8025C400;
	if (game.mPlayer->mMoveTranslate.y < leticker->mMoveTranslate.y - 5.0f) {
		return FALSE;
	}

	CPad pad(0);
	const f32 x        = game.mPlayer->mMoveTranslate.x - leticker->mMoveTranslate.x;
	const f32 z        = game.mPlayer->mMoveTranslate.z - leticker->mMoveTranslate.z;
	f32 heading        = (f32)atan2(x, z) - HSD_JObjGetRotationY(leticker->mJObj);
	const s32 quadrant = GetFacingQuadrant(heading);
	switch (quadrant) {
	case 0:
		heading = 0.0f;
		break;
	case 1:
		heading = HALF_PI;
		break;
	case 2:
		heading = 2.0f * HALF_PI;
		break;
	case 3:
		heading = -HALF_PI;
		break;
	}

	if (!leticker->mCrankActive) {
		leticker->mCrankActive = 1;
		leticker->mStackStop   = 0;
		if (leticker->mState == XObjLeticker::LETICKER_RIDE) {
			game.GetObject(leticker->mLinked[0])->mStatus.mFlags &= ~DRAW_OBJECT;
			PlayAnimation(game.GetObject(leticker->mLinked[0]), 0);
		} else {
			StartCrankCamera(leticker);
		}
		if (leticker->mState == XObjLeticker::LETICKER_TURN) {
			leticker->mLevel       = leticker->mLevelTable[quadrant];
			leticker->mTravelLimit = XObjLeticker::TRAVEL_PER_LEVEL * leticker->mLevel;
		}
		if (leticker->mPtcl) {
			((CParticle*)game.mParticle)->Kill(LETICKER_PARTICLE);
			leticker->mPtcl = 0;
		}
	}

	if (leticker->mStackStop) {
		if (!(pad.mPad->mButton & HSD_PAD_STICK_DOWN)) {
			return --leticker->mTurnFrames > 0;
		}
		leticker->mStackStop = 0;
	}
	++leticker->mTurnFrames;
	const f32 travelStep         = power * leticker->mPowerScale;
	const BOOL withinTurnTimeout = leticker->mTurnFrames < 40;

	switch (leticker->mState) {
	case XObjLeticker::LETICKER_STACK:
		if (!fn_800E29B8(leticker, heading)) {
			if (leticker->mHeight == leticker->GetStackHeight()) {
				PlayStackStop(leticker);
			}
			return TRUE;
		}
		break;
	case XObjLeticker::LETICKER_TURN:
		if (!fn_800E260C(leticker, heading)) {
			return withinTurnTimeout;
		}
		break;
	case XObjLeticker::LETICKER_RIDE:
		SetCameraTargetFromPosition(leticker);
		game.GetObject(leticker->mLinked[0])->SetPos(leticker->mMoveTranslate, 0);
		game.GetObject(leticker->mLinked[0])->SetRotateY(leticker->mMoveRotate.y, 1.0f);
		if (leticker->mTravelLimit <= leticker->mTravel + travelStep) {
			game.GetObject(leticker->mLinked[0])->mStatus.mFlags |= DRAW_OBJECT;
			PlayAnimation(game.GetObject(leticker->mLinked[0]), 1);
		} else {
			XObj* linked = game.GetObject(leticker->mLinked[0]);
			if (linked->mAnimId != 0) {
				PlayAnimation(linked, 0);
			}
		}
		break;
	}

	if (game.mPlayer->mParams.mBattery <= 0.0f) {
		return FALSE;
	}
	if (!(pad.mPad->mButton & HSD_PAD_STICK_DOWN)) {
		leticker->mTravel += travelStep;
		if (leticker->mTravelLimit <= leticker->mTravel) {
			leticker->mTravel = leticker->mTravelLimit;
			return withinTurnTimeout;
		}
	} else {
		leticker->mTravel -= travelStep;
		if (leticker->mTravel < 0.0f) {
			leticker->mTravel = 0.0f;
			return withinTurnTimeout;
		}
	}

	if (leticker->mAnimId != 1 && leticker->mAnimId != 2) {
		PlayAnimation(leticker, 1);
	}
	return TRUE;
}

/**
 * @note Address: 0x800E3AF0
 * @note Size: 0x4
 */
// The crank's hit callback leaves the object alone.
extern "C" void fn_800E3AF0(XObjLeticker*, const Vec&, f32)
{
}

namespace {
inline void SetLinkedObjects(XObjLeticker* leticker, s32 count, const s32* args)
{
	CGame& game            = lbl_8025C400;
	leticker->mLinkedCount = 0;
	leticker->mLevel       = args[1];
	for (s32 i = 0; i < 4; ++i) {
		leticker->mLevelTable[i] = leticker->mLevel;
	}
	for (s32 i = 2; i < count && leticker->mLinkedCount < 2; ++i) {
		leticker->mLinked[leticker->mLinkedCount++] = args[i];
	}
	SetCameraTargetFromPosition(leticker);
	leticker->mPowerScale = 1.0f;
	if (leticker->mLinkedCount > 0) {
		XObj* linked = game.GetObject(leticker->mLinked[0]);
		switch (linked->mCoord._00->_00) {
		case 0xEE: {
			leticker->mState = XObjLeticker::LETICKER_STACK;
			leticker->mFunc  = lbl_8022A034.mStackUpdate;
			if (leticker->mLevel > 30) {
				leticker->mLevel = 30;
			}
			XObjFloor& floor = leticker->mStackFloors[0];
			floor.mId        = 2;
			floor._04[0]     = 0;
			floor._04[1]     = 1620;
			floor._04[2]     = 0;
			floor._10        = 0;
			floor._14[0]     = 400;
			floor._14[1]     = 1000;
			floor._14[2]     = 200;
			HSD_JObjSetFlagsAll(GetJointByPath(linked->mJObj, &lbl_80660260, 1), 0x10);
			break;
		}
		case 0x114:
			leticker->mState = XObjLeticker::LETICKER_TURN;
			leticker->mFunc  = lbl_8022A034.mTurnUpdate;
			if (leticker->mLevel > 10) {
				leticker->mLevel = 10;
			}
			break;
		case 0x266:
			leticker->mState = XObjLeticker::LETICKER_RIDE;
			leticker->mFunc  = NULL;
			for (s32 i = 0; leticker->mFloors[i].mId != -1; ++i) {
				leticker->_250[0] |= 1U << i;
			}
			fn_8008C7CC(leticker);
			break;
		}
	}
	leticker->mTravelLimit   = XObjLeticker::TRAVEL_PER_LEVEL * leticker->mLevel;
	leticker->mHeight        = 0.0f;
	leticker->mStackAtHeight = 0;
	leticker->mCameraBounded = 0;
	leticker->mCurrentLevel  = 0;
}

inline void SetCrankPose(XObjLeticker* leticker, s32 count, const s32* args)
{
	CGame& game                  = lbl_8025C400;
	leticker->mTravel            = count >= 2 ? XObjLeticker::TRAVEL_PER_LEVEL * args[1] : 0.0f;
	leticker->mHeading           = count >= 3 ? DEG2RAD * args[2] : 0.0f;
	const bool updateStackHeight = count >= 4 && args[3] != 0;
	if (leticker->mLinkedCount == 0) {
#if !defined(VERSION_PAL)
		OSReport(lbl_8020AABC);
#endif
		return;
	}

	switch (leticker->mState) {
	case XObjLeticker::LETICKER_STACK: {
		XObj* first  = game.GetObject(leticker->mLinked[0]);
		XObj* second = game.GetObject(leticker->mLinked[1]);
		if (updateStackHeight) {
			leticker->mHeight       = leticker->GetStackHeight();
			leticker->mCurrentLevel = (s32)(leticker->mHeight * 0.25f);
		}
		first->SetRotateY(leticker->mHeading + HSD_JObjGetRotationY(leticker->mJObj), 0.1f);
		second->SetRotateY(leticker->mHeading + HSD_JObjGetRotationY(leticker->mJObj), 0.1f);
		break;
	}
	case XObjLeticker::LETICKER_TURN: {
		XObj* linked            = game.GetObject(leticker->mLinked[0]);
		leticker->mCurrentLevel = 0;
		PlayAnimation(linked, 0);
		linked->SetRotateY(leticker->mHeading + HSD_JObjGetRotationY(leticker->mJObj), 0.1f);
		break;
	}
	case XObjLeticker::LETICKER_RIDE:
		PlayAnimation(leticker, 0);
		leticker->mTravel = 0.0f;
		leticker->mMode   = 0;
		break;
	}
}

inline s32 QueryCrank(const XObjLeticker* leticker, s32 query)
{
	switch (query) {
	case 0:
		return (s32)((9.0f + leticker->mTravel) / XObjLeticker::TRAVEL_PER_LEVEL);
	case 1:
		return 90 * GetFacingQuadrant(leticker->mHeading);
	case 2:
		// Retail treats an unordered comparison as having reached the limit.
		return !(leticker->mTravel < leticker->mTravelLimit);
	case 3:
		return leticker->mCrankActive != 0;
	case 4:
		return (s32)(SCRIPT_SCALE * leticker->mPowerScale);
	}
	return 0;
}

inline void ConfigureCrank(XObjLeticker* leticker, const s32* args)
{
	switch (args[1]) {
	case 0:
		leticker->mPowerScale = (f32)args[2] / SCRIPT_SCALE;
		break;
	case 1:
		for (s32 i = 0; i < 4; ++i) {
			leticker->mLevelTable[i] = args[i + 2];
		}
#if !defined(VERSION_PAL)
		for (s32 i = 0; i < 4; ++i) {
			OSReport(lbl_8020AAE0, i, leticker->mLevelTable[i]);
		}
#endif
		break;
	case 2:
		leticker->mCameraBounded = 1;
		leticker->mCameraMinX    = (f32)args[2] / SCRIPT_SCALE;
		leticker->mCameraMaxX    = (f32)args[3] / SCRIPT_SCALE;
		leticker->mCameraMinZ    = (f32)args[4] / SCRIPT_SCALE;
		leticker->mCameraMaxZ    = (f32)args[5] / SCRIPT_SCALE;
		break;
	}
}

inline void RunRideCommand(XObjLeticker* leticker, XObjChr* player, s32 count, const s32* args)
{
	if (leticker->mState != XObjLeticker::LETICKER_RIDE) {
		return;
	}
	CGame& game  = lbl_8025C400;
	XObj* linked = game.GetObject(leticker->mLinked[0]);
	switch (args[1]) {
	case 0:
		leticker->mTravel = 0.0f;
		PlayAnimation(leticker, 0);
		PlayAnimation(linked, 0);
		player->_980.mFlags = 0;
		player->_980.mFlags |= 0x20000000;
		player->_980.mFlags |= 7;
		player->mPadReset = TRUE;
		player->SetRotationY(leticker->mMoveRotate.y, 0);
		leticker->mMode = 0;
		break;
	case 1:
	case 2: {
		const s32 route = args[1];
		PlayAnimation(leticker, 3 + route);
		linked->mStatus.mFlags |= DRAW_OBJECT;
		PlayAnimation(linked, 1 + route);
		linked->SetPos(leticker->mMoveTranslate, 0);
		player->_980.mFlags = 0;
		player->_980.mFlags |= 0x40000000;
		player->mPadReset = FALSE;
		fn_8001E660((CSound*)&game.mSound, 176);
		fn_8001E904((CSound*)&game.mSound, 173 + route, 255);
		leticker->mMode = 10;
		break;
	}
	case 3:
		if (count < 3 || args[2] != 0) {
			player->mLift.mState = 1;
			player->mLift.SetTarget(&player->mPlug);
			player->mLift._24 = 0;
		} else if (player->mLift.mTarget != NULL) {
			player->mLift.mState = 6;
		}
		break;
	}
	leticker->mFunc = lbl_8022A034.mRideUpdate;
}
} // namespace

/**
 * @note Address: 0x800E3AF4
 * @note Size: 0xC9C
 */
extern "C" s32 fn_800E3AF4(XObjLeticker* leticker, s32 count, s32* args)
{
	XObjChr* player = lbl_8025C400.mPlayer;
	switch (args[0]) {
	case LETICKER_SET_LINKS:
		SetLinkedObjects(leticker, count, args);
		break;
	case LETICKER_SET_POSE:
		SetCrankPose(leticker, count, args);
		break;
	case LETICKER_SET_PARTICLE:
		if (args[1] != 0) {
			leticker->mPtcl = 1;
			HSD_JObj* joint = GetJointByPath(leticker->mJObj, &lbl_80660264, 1);
			((CParticle*)lbl_8025C400.mParticle)->Create(LETICKER_PARTICLE, 0, joint, TRUE);
		} else {
			leticker->mPtcl = 0;
		}
		break;
	case LETICKER_QUERY:
		return QueryCrank(leticker, args[1]);
	case LETICKER_CONFIGURE:
		ConfigureCrank(leticker, args);
		break;
	case LETICKER_RIDE_COMMAND:
		RunRideCommand(leticker, player, count, args);
		break;
	}
	return 0;
}
