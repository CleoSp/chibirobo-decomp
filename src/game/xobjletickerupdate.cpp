#include "game/xobjleticker.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/hsd_cobj.h"
#include "game/xchr.h"

extern "C" {
extern XObjFloor* lbl_8022A008[11]; // One floor list per turn-platform level.
extern XObjFloor* lbl_8065A6D0[2];  // Extended and resting stack crank floors.
}

namespace {
const u64 CRANK_FLOOR     = 0x0800000000000000ULL;
const s32 TURN_LEVEL_SFX  = 172;
const s32 STACK_LEVEL_SFX = 168;

inline f32 CurrentFrame(XObj* object)
{
	HSD_AObj* animation = GetAObj(object->mJObj);
	return animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
}

inline f32 EndFrame(XObj* object)
{
	HSD_AObj* animation = GetAObj(object->mJObj);
	return animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
}

inline void SetAnimation(XObj* object, s32 id, f32 rate = 1.0f)
{
	object->SetAnim(id, FALSE, NULL, NULL, NULL, 0.0f, rate, 0.0f, 10.0f);
}

inline void RestoreCrankAnimation(XObjLeticker* leticker)
{
	leticker->vf12C(1, 0, 0, 0, 0.5f);
	SetAnimation(leticker, 0);
}

inline void SetFloorList(XObj* object, XObjFloor* floors)
{
	object->mFloors = floors;
	object->_250[1] = 0;
	object->_250[0] = 0;
}

} // namespace

/**
 * @note Address: 0x800E5688
 * @note Size: 0x410
 */
extern "C" void fn_800E5688(XObjLeticker* leticker)
{
	CGame& game     = lbl_8025C400;
	s32 targetLevel = (s32)leticker->mTravel / XObjLeticker::TRAVEL_PER_LEVEL;
	if (targetLevel > leticker->mLevel) {
		targetLevel = 10;
	}
	XObj* platform = game.GetObject(leticker->mLinked[0]);
	if (leticker->mCurrentLevel != targetLevel) {
		const f32 end = EndFrame(platform);
		if (end <= CurrentFrame(platform)) {
			if (leticker->mCurrentLevel < targetLevel) {
				++leticker->mCurrentLevel;
				SetAnimation(platform, leticker->mCurrentLevel, leticker->mCrankActive ? 1.0f : 8.0f);
			} else if (leticker->mCrankActive) {
				--leticker->mCurrentLevel;
				SetAnimation(platform, 24 - leticker->mCurrentLevel, 2.0f);
				if (leticker->mCurrentLevel == 0) {
					platform->mAnmQueue.Add(0, 0, 100);
				}
			} else {
				leticker->mTravel = (leticker->mCurrentLevel - 1) * XObjLeticker::TRAVEL_PER_LEVEL;
			}
			if (leticker->mCrankActive) {
				fn_8001E904((CSound*)&game.mSound, TURN_LEVEL_SFX, 255);
				HSD_AudioSFXSetPitchByID(TURN_LEVEL_SFX, leticker->GetCrankSoundPitch());
			}
		}
		SetFloorList(platform, lbl_8022A008[leticker->mCurrentLevel]);
		fn_8008D220(platform);
		fn_8008C8A4(platform);
	}
	if (!(leticker->mStatus.mFlags & CRANK_FLOOR)) {
		RestoreCrankAnimation(leticker);
	}
}

/**
 * @note Address: 0x800E5A98
 * @note Size: 0x3E0
 */
extern "C" void fn_800E5A98(XObjLeticker* leticker)
{
	CGame& game    = lbl_8025C400;
	XObj* platform = game.GetObject(leticker->mLinked[0]);
	XObj* stack    = game.GetObject(leticker->mLinked[1]);
	if (platform == NULL || stack == NULL) {
		return;
	}

	const f32 targetHeight = leticker->GetStackHeight();
	if (leticker->mHeight == targetHeight) {
		leticker->mStackAtHeight = 1;
	} else if (leticker->mHeight < targetHeight) {
		leticker->mHeight += 0.5f;
		if (targetHeight < leticker->mHeight) {
			leticker->mHeight = targetHeight;
		}
	} else if (targetHeight < leticker->mHeight && 0.0f < leticker->mHeight) {
		leticker->mHeight -= 0.5f;
		if (leticker->mHeight < 0.0f) {
			leticker->mHeight = 0.0f;
		}
	}
	if (leticker->mHeight <= 2.5f) {
		leticker->mHeight = 2.5f;
	}

	const s32 level = (s32)(leticker->mHeight * 0.25f);
	if (level != leticker->mCurrentLevel) {
		CSound* sound = (CSound*)&game.mSound;
		if (!fn_8001E6C8(sound, STACK_LEVEL_SFX)) {
			fn_8001E904(sound, STACK_LEVEL_SFX, 255);
		}
		HSD_AudioSFXSetPitchByID(STACK_LEVEL_SFX, leticker->GetCrankSoundPitch());
		leticker->mCurrentLevel  = level;
		leticker->mStackAtHeight = 0;
	}

	const f32 height = HSD_JObjGetTranslationY(leticker->mJObj) + leticker->mHeight;
	stack->SetTranslateY(9.0f + height, 0);
	leticker->mCameraTarget = stack->mMoveTranslate;

	if (leticker->mStatus.mFlags & CRANK_FLOOR) {
		// Extend the crank's sloped floor to the height of the stack.
		const f32 rise   = leticker->mHeight < 10.0f ? 19.0f : 5.0f + (9.0f + leticker->mHeight) - 2.0f;
		XObjFloor* floor = lbl_8065A6D0[0];
		floor->_14[1]    = (s32)rise * 100;
		floor->_04[1]    = (s32)(rise / sqrtf(3.0f)) * 100;
		SetFloorList(leticker, floor);
		fn_8008D220(leticker);
		fn_8008C8A4(leticker);
	} else {
		const s32 floorLevel = (s32)((leticker->mHeight - 12.5f) * 0.25f);
		XObjFloor& floor     = leticker->mStackFloors[0];
		floor._04[1]         = 1620 + 169 * floorLevel;
		floor._14[1]         = 1000 + 400 * floorLevel;
		SetFloorList(platform, leticker->mStackFloors);
		fn_8008C8A4(platform);
		SetFloorList(leticker, lbl_8065A6D0[1]);
		fn_8008D220(leticker);
		fn_8008C8A4(leticker);
		RestoreCrankAnimation(leticker);
	}
}

/**
 * @note Address: 0x800E5E78
 * @note Size: 0x598
 */
extern "C" void fn_800E5E78(XObjLeticker* leticker, u32 frames)
{
	if (leticker->mAnimId == 1 || leticker->mAnimId == 3) {
		const f32 end = EndFrame(leticker);
		if (end <= CurrentFrame(leticker) + (f32)frames) {
			SetAnimation(leticker, leticker->mAnimId == 1 ? 2 : 0);
		}
	}

	fn_80090ED4(leticker, frames);
	leticker->mElapsedFrames += frames;
	if (leticker->mFunc != NULL) {
		(leticker->*leticker->mFunc)();
	}

	// The handle joint turns towards the player relative to the crank's root.
	s32 path[2]       = { 0, 0 };
	HSD_JObj* handle  = GetJointByPath(leticker->mJObj, path, 2);
	CGame& game       = lbl_8025C400;
	const f32 x       = game.mPlayer->mMoveTranslate.x - leticker->mMoveTranslate.x;
	const f32 z       = game.mPlayer->mMoveTranslate.z - leticker->mMoveTranslate.z;
	const f32 heading = (f32)atan2(x, z) - HSD_JObjGetRotationY(leticker->mJObj);
	HSD_JObjSetRotationY(handle, heading);

	const s32 animation = leticker->mAnimId;
	const f32 frame     = CurrentFrame(leticker);
	const u8 volume     = fn_8001DF00((CSound*)&game.mSound, &leticker->mMoveTranslate, 0);
	leticker->mSfx.Update(animation, frame, volume);
}
