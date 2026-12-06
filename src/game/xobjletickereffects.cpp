#include "game/xobjleticker.h"
#include "game/cgame.h"
#include "game/cgs.h"
#include "game/gmath.h"
#include "game/xchr.h"

extern "C" {
BOOL fn_800E4790(CXObj* object, HSD_JObj* joint);
void PSMTXMultVecArray(const Mtx matrix, const Vec* source, Vec* dest, u32 count);
}

/**
 * @note Address: 0x800E4AAC
 * @note Size: 0x3AC
 */
extern "C" s32 fn_800E4AAC(XObj* leticker, const Vec* position)
{
	const f32 x        = position->x - leticker->mMoveTranslate.x;
	const f32 z        = position->z - leticker->mMoveTranslate.z;
	const f32 approach = WrapAngle((f32)atan2(x, z) - leticker->mMoveRotate.y);
	if (leticker->mMoveTranslate.y + 3.0f < lbl_8025C400.mPlayer->mMoveTranslate.y) {
		return 0;
	}

	// The four approach directions correspond to four interaction joints.
	// The negative result selects the interaction for that direction.
	s32 direction;
	if ((f32)cos(DEG2RAD * 45.0f) < (f32)cos(approach)) {
		direction = 0;
	} else if ((f32)cos(approach) < (f32)cos(DEG2RAD * 225.0f)) {
		direction = 1;
	} else if (0.0f < (f32)sin(approach)) {
		direction = 2;
	} else {
		direction = 3;
	}
	static const s32 approachJoints[4] = { 2, 6, 4, 8 };
	s32 path[2]                        = { 0, approachJoints[direction] };
	HSD_JObj* joint                    = GetJointByPath(leticker->mJObj, path, 2);
	return fn_800E4790(leticker, joint) ? -1 - direction : 0;
}

/**
 * @note Address: 0x800E4E58
 * @note Size: 0x364
 */
extern "C" void fn_800E4E58(XObjLeticker* leticker)
{
	CGame& game  = lbl_8025C400;
	XObj* linked = game.GetObject(leticker->mLinked[0]);
	if (leticker->mState != XObjLeticker::LETICKER_RIDE || !(0.0f < leticker->mTravel)) {
		return;
	}
	if (!leticker->mCrankActive && linked->mAnimId != 1) {
		return;
	}

	enum { POINT_COUNT = 50, RIDE_SFX = 176 };
	Vec points[POINT_COUNT];
	u32 colors[POINT_COUNT];
	Mtx localToWorld;
	const CObjVec& position = leticker->mMoveTranslate;
	PSMTXTrans(localToWorld, position.x, position.y, position.z);

	// Cranking animates a coil with a fixed radius and a rise scaled by progress.
	const s32 waveDegrees = (s32)((u32)leticker->mElapsedFrames * 5U);
	const f32 wave        = (f32)sin(DEG2RAD * waveDegrees);
	const f32 spacing     = 6.0f * (leticker->mTravel / leticker->mTravelLimit) * wave + 72.0f;
	for (s32 i = 0; i < POINT_COUNT; ++i) {
		const f32 angleOffset = DEG2RAD * (spacing * i);
		const f32 angle       = DEG2RAD * leticker->mElapsedFrames + angleOffset;
		const f32 rise        = 0.2f * ((24.0f * i) / POINT_COUNT) * leticker->mTravel / leticker->mTravelLimit;
		points[i].x           = 7.1f * (f32)sin(angle);
		points[i].y           = 12.0f + rise;
		points[i].z           = 7.1f * (f32)cos(angle);
		const s32 alpha       = 32 + ((48 - i) * 32) / 48;
		colors[i]             = 0x0040F000 | alpha;
	}

	// The final segment doubles back to an earlier sample on the coil.
	points[POINT_COUNT - 1] = points[44];
	PSMTXMultVecArray(localToWorld, points, points, POINT_COUNT);
	fn_80198F1C((CGs*)game.mGs, points, colors, POINT_COUNT);

	CSound* sound = (CSound*)&game.mSound;
	if (!fn_8001E6C8(sound, RIDE_SFX)) {
		fn_8001E904(sound, RIDE_SFX, 255);
		HSD_AudioSFXSetPitchByID(RIDE_SFX, leticker->GetCrankSoundPitch());
	} else {
		const u8 volume = fn_8001DF00(sound, &linked->mMoveTranslate, 0);
		fn_8001E468(sound, RIDE_SFX, volume, 0);
	}
}
