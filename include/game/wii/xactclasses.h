#ifndef _GAME_WII_XACTCLASSES_H
#define _GAME_WII_XACTCLASSES_H

#include "game/wii/xactdata.h"

class CPadOne;
struct EffectInstance;

// hanging from a ledge
class XActHang : public XAction {
public:
	XActHang();
	~XActHang();

	BOOL mStickAway;      // _2C, set when the stick points away
	Vec mHangStartOffset; // _30, player position relative to the target
	Vec mFloorCenter;     // _3C
	f32 mDistance;        // _48
	u8 _4C[0x50 - 0x4C];  // _4C

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActHang) == 0x50);

class XActJump : public XAction {
public:
	XActJump();
	~XActJump();

	Vec mArcPosition;    // _2C, horizontal position and starting height
	f32 mRise;           // _38
	f32 mArcAngle;       // _3C
	f32 mArcStep;        // _40
	f32 mForward;        // _44
	f32 mStrength;       // _48
	f32 mTargetStrength; // _4C
	f32 mTargetHeight;   // _50

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActJump) == 0x54);

class XActLadder : public XAction {
public:
	XActLadder();
	~XActLadder();

	BOOL mBPressed; // _2C, set when b is pressed on it
	Vec mPos;       // _30, where he hangs, in front of the ladder
	f32 mDist;      // _3C, how far he still has to go to get there
	f32 mAngle;     // _40, from mPos to where he started

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActLadder) == 0x44);

class XActRope : public XAction {
public:
	XActRope();
	~XActRope();

	Vec mPos;   // _2C, horizontal approach point
	f32 mDist;  // _38
	f32 mAngle; // _3C

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActRope) == 0x40);

class XActPush : public XAction {
public:
	XActPush();
	~XActPush();

	u8 _2C[0x34 - 0x2C];       // _2C
	CVec _34;                  // _34, no access in any edition
	CVec _44;                  // _44
	BOOL mPushPositionClamped; // _54

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActPush) == 0x58);

class XActTumble : public XAction {
public:
	XActTumble();
	~XActTumble();

	XActTumbleFade mFade;          // _2C
	f32 mSavedYaw;                 // _40
	EffectInstance* mIdleParticle; // _44, the sleep effect while he lies idle

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActTumble) == 0x48);

class XActCopter : public XAction {
public:
	XActCopter();
	~XActCopter();

	f32 mTime;  // _2C, how long he can stay up; on the Wii a copter parameter count of hundredths of a second in frames
	f32 mPhase; // _30, of the bob, where the propeller bob is in its sine
	f32 mBob;   // _34, how high the bob lifts him, the height the copter joint rides at

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActCopter) == 0x38);

// the radar action. the fields the Wii reaches are the GameCube layout's own,
// XObjChr keeps it at _95D4
class XActRadar : public XAction {
public:
	XActRadar();
	~XActRadar();

	XObj* mTarget;         // _2C
	RadarAimAxis mYaw;     // _30
	RadarAimAxis mPitch;   // _3C
	RadarBeamColors mBeam; // _48
	f32 mFade;             // _B0
	f32 mAngle[2];         // _B4
	f32 mTargetDistance;   // _BC, surface distance or NAN when there is no target

	void HandleInput(const CPadOne& pad, f32& moveWeight);
};
STATIC_ASSERT(sizeof(XActRadar) == 0xC0);

#endif
