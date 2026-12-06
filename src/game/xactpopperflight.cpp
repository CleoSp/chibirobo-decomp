#include "game/xact.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/csound.h"
#include "game/xobjmap.h"
#include <stdlib.h>

extern "C" void PSMTXTrans(Mtx matrix, f32 x, f32 y, f32 z);
extern "C" void PSMTXRotRad(Mtx matrix, char axis, f32 angle);
extern "C" void fn_800C21A0(XActPopperShot* shot);

static inline void SteerPopperAngle(f32& angle, f32 destination, u32 frames)
{
	f32 difference = WrapAngle(destination - angle);
	f32 turn       = (difference > PI ? TWO_PI - difference : difference) / PI;
	if (difference > PI) {
		angle -= DEG2RAD * (14.0f * turn) * frames;
	} else {
		angle += DEG2RAD * (14.0f * turn) * frames;
	}
}

/**
 * @note Address: 0x800C186C
 * @note Size: 0x934
 */
// advances a shot and fades the launch and impact rings
extern "C" void fn_800C186C(XActPopperShot* shot, u32 frames)
{
	if (shot->mActive) {
		XObj* target = shot->mHomingTarget;
		if (target != NULL) {
			f32 offset = 0.5f * target->vf114();
			CVec aim   = fn_800C159C(target->mMoveTranslate, offset);
			f32 dx     = aim.x - shot->mPos.x;
			f32 dz     = aim.z - shot->mPos.z;
			SteerPopperAngle(shot->mYaw, (f32)atan2(dx, dz), frames);

			f32 dy        = aim.y - shot->mPos.y;
			f32 elevation = (f32)atan2(sqrtf(dx * dx + dz * dz), sqrtf(dy * dy));
			f32 pitch     = dy < 0.0f ? HALF_PI - elevation : elevation - HALF_PI;
			SteerPopperAngle(shot->mPitch, pitch, frames);
		}

		shot->mDistanceTraveled += shot->mSpeed * frames;
		Mtx translation, yaw, pitch, direction;
		PSMTXTrans(translation, shot->mPos.x, shot->mPos.y, shot->mPos.z);
		PSMTXRotRad(yaw, 'y', shot->mYaw);
		PSMTXRotRad(pitch, 'x', shot->mPitch);
		PSMTXConcat(translation, yaw, direction);
		PSMTXConcat(direction, pitch, direction);
		Vec movement = { 0.0f, 0.0f, shot->mSpeed * frames };
		PSMTXMultVec(direction, &movement, &shot->mPos);

		if (shot->mGen != NULL || shot->mChargeGen != NULL) {
			HSD_JObjSetTranslate(shot->mJoint, &shot->mPos);
			HSD_JObjSetRotationY(shot->mJoint, shot->mYaw);
			HSD_JObjSetRotationX(shot->mJoint, shot->mPitch);
		}

		if (shot->mDistanceTraveled >= shot->mRange) {
			shot->mActive          = FALSE;
			shot->mRing[1].mPos    = shot->mPos;
			shot->mRing[1].mAmount = 0.9f;
			shot->mRing[1].mRadius = 40.0f;
			shot->mRing[1].mColor  = 0x64FF6496;
			CParticle* particles   = (CParticle*)lbl_8025C400.mParticle;
			if (shot->mGen != NULL) {
				particles->Kill(shot->mGen);
				shot->mGen = NULL;
			}
			if (shot->mChargeGen != NULL) {
				particles->Kill(shot->mChargeGen);
				shot->mChargeGen = NULL;
			}
		} else {
			fn_800C21A0(shot);
		}

		for (s32 i = ARRAY_SIZE(shot->mHistory) - 1; i > 0; --i) {
			shot->mHistory[i] = shot->mHistory[i - 1];
		}
		shot->mHistory[0] = shot->mPos;
	} else if (shot->mHitTarget != NULL) {
		shot->mHitTarget->vf138(shot->mPos, shot->mStrength * shot->mKind);
		shot->mHitTarget = NULL;
	}

	fn_80024D84(&shot->mPtcl, frames);
	for (s32 i = 0; i < ARRAY_SIZE(shot->mRing); ++i) {
		XActPopperRing& ring = shot->mRing[i];
		if (ring.mAmount > 0.0f) {
			ring.mAmount -= 0.05f * frames;
			if (ring.mAmount < 0.0f) {
				ring.mAmount = 0.0f;
			}
		}
	}
}

/**
 * @note Address: 0x800C21A0
 * @note Size: 0x874
 */
// checks the shot's position against objects, then the map floor
extern "C" void fn_800C21A0(XActPopperShot* shot)
{
	const f32 radius = 0.8f;
	Vec position     = shot->mPos;
	bool hit         = false;
	for (s32 i = 0; i < lbl_8025C400.mObjectCount; ++i) {
		XObj* object = lbl_8025C400.GetObject(i);
		u64 flags    = object->mStatus.mFlags;
		if (!(flags & 1ULL) || !(flags & 0x10000ULL) || (flags & 0x40000ULL) || (flags & 0x2000000000000ULL) || (flags & 0x100000ULL)) {
			continue;
		}

		f32 dx = object->mMoveTranslate.x - position.x;
		f32 dz = object->mMoveTranslate.z - position.z;
		if (sqrtf(dx * dx + dz * dz) > 100.0f + (radius + object->_6F8)) {
			continue;
		}

		CVec from(position), to(position), normal, contact;
		if ((object->vfFC(&from, &to, radius, radius, &normal, &contact, 0, 0) & 3) == 3) {
			hit = true;
			shot->mPos.Set(contact);
			if (lbl_8025C400._5D080 != NULL) {
				shot->mHitTarget = object;
			} else {
				object->vf138(shot->mPos, shot->mStrength * shot->mKind);
			}
		}
	}

	if (!hit) {
		XObjMap* map = (XObjMap*)lbl_8025C400.mPools[0].mObjects;
		f32 limit    = 0.2f + position.y;
		s32 start    = 0;
		for (; start < map->mTrigonCount; ++start) {
			if (map->mTrigon[map->mTrigonOrder[start]].mMinY <= limit) {
				break;
			}
		}
		if (start == map->mTrigonCount) {
			start = 0;
		}
		for (s32 i = 0; i < map->mTrigonCount; ++i) {
			s32 index = map->mTrigonOrder[(start + i) % map->mTrigonCount];
			f32 floorY;
			if (map->mTrigon[index].Check(&position, &floorY, NULL) >= 0) {
				if (position.y <= floorY) {
					hit = true;
					shot->mPos.Set(position.x, floorY, position.z);
				}
				break;
			}
		}
	}

	if (hit) {
		for (s32 i = 0; i < 20; ++i) {
			f32 angle      = DEG2RAD * (rand() % 360);
			f32 vx         = (f32)sin(angle);
			vx             = vx * (rand() % 100) / 200.0f;
			f32 vz         = (f32)cos(angle);
			vz             = vz * (rand() % 100) / 200.0f;
			f32 vy         = (rand() % 80 + 50) / 100.0f;
			f32 width      = (rand() % 300 + 200) / 500.0f;
			f32 height     = (rand() % 200 + 10) / 500.0f;
			Vec size       = { width, height, 1.0f };
			Vec velocity   = { vx, vy, vz };
			CPtclOne* dust = fn_80024E50(&shot->mPtcl, &shot->mPos, &size, &velocity, 0xC8C8FFFF);
			if (dust == NULL) {
				break;
			}
			dust->mAlpha      = ((rand() & 63) + 192) / 255.0f;
			dust->mAlphaStep  = 0.03f;
			dust->mAngleSpeed = DEG2RAD * ((rand() & 63) - 32);
		}
		fn_8001E904((CSound*)&lbl_8025C400.mSound, shot->mKind == 1 ? 0x194 : 0x197, 255);

		shot->mActive          = FALSE;
		shot->mRing[1].mPos    = shot->mPos;
		shot->mRing[1].mAmount = 0.9f;
		shot->mRing[1].mRadius = 100.0f;
		shot->mRing[1].mColor  = 0x6464FF96;
		CParticle* particles   = (CParticle*)lbl_8025C400.mParticle;
		if (shot->mGen != NULL) {
			particles->Kill(shot->mGen);
			shot->mGen = NULL;
		}
		if (shot->mChargeGen != NULL) {
			particles->Kill(shot->mChargeGen);
			shot->mChargeGen = NULL;
		}
	}
}
