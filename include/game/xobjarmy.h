#ifndef _GAME_XOBJARMY_H
#define _GAME_XOBJARMY_H

#include "game/xobj.h"
#include "game/csound.h"

// one of the army's shots, it flies until mLife runs out or it hits chibi robo
struct XObjArmyShot {
	s32 mActive; // _00
	u32 mLife;   // _04
	CVec mPos;   // _08
	CVec mVel;   // _18
	f32 mSpeed;  // _28
	s32 mPhase;  // _2C, 0 flying, 1 bouncing off, 2 lying on the floor

	void Move()
	{
		mPos.x += mSpeed * mVel.x;
		mPos.y += mSpeed * mVel.y;
		mPos.z += mSpeed * mVel.z;
	}
};
STATIC_ASSERT(sizeof(XObjArmyShot) == 0x30);

class XObjArmy : public XObj {
public:
	typedef void (XObjArmy::*Func)();

	enum Flags {
		IGNORE_HITS       = 0x1,
		SPECIAL_FLOOR     = 0x2,
		QUIET_SHOTS       = 0x80,
		FULL_SOUND_VOLUME = 0x100,
	};
	enum EncounterFlags {
		SHOT_HIT    = 0x1,
		SKIP_ANIM_7 = 0x2,
	};

	// _00-_980 = XObj
	Func mFunc;             // _980
	s32 mStep;              // _98C
	s32 mTimer;             // _990
	f32 _994;               // _994
	u8 _998[0x9A0 - 0x998]; // _998
	CStatus mFlags;         // _9A0
	CVec mShotTarget;       // _9A8, world-space aim point for the scripted shot
	s32 mNext;              // _9B8, what to do once the wait is over
	XObjArmyShot mShots[5]; // _9BC
	AnimSfx mSfx;           // _AAC
	u8 _ABC[0xAC0 - 0xABC]; // _ABC

	XObjArmy();

	virtual void UpdateAnimSound(); // _148

	f32 CurrentFrame() const
	{
		HSD_AObj* animation = GetAObj(mJObj);
		return animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
	}

	f32 EndFrame() const
	{
		HSD_AObj* animation = GetAObj(mJObj);
		return animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
	}

	static f32 FacingAngle(const Vec& from, const Vec& to)
	{
		const f32 x = to.x - from.x;
		const f32 z = to.z - from.z;
		return sqrtf(x * x + z * z) != 0.0f ? WrapAngle((f32)atan2(x, z)) : 0.0f;
	}
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(XObjArmy) == 0xAB0);
#else
STATIC_ASSERT(sizeof(XObjArmy) == 0xAC0);
#endif

extern "C" {
// the army's ptmf constants
extern XObjArmy::Func lbl_8022A6A4;
extern XObjArmy::Func lbl_8022A6B0[5];
}

#endif
