#ifndef _GAME_XOBJLETICKER_H
#define _GAME_XOBJLETICKER_H

#include "game/xobj.h"
#include "game/csound.h"

// carries up to two other objects along with it, its camera is CCameraActionLeticker
class XObjLeticker : public XObj {
public:
	typedef void (XObjLeticker::*Func)();
	enum { TRAVEL_PER_LEVEL = 10 };
	enum Mechanism {
		LETICKER_STACK = 1,
		LETICKER_TURN  = 2,
		LETICKER_RIDE  = 3,
	};

	// _00-_980 = XObj
	Func mFunc;                // _980, null while idle
	s32 mMode;                 // _98C, 10 holds chibi robo on joint 9
	s32 mLinked[2];            // _990, object table indices that move with it
	s32 mLinkedCount;          // _998
	s32 mCurrentLevel;         // _99C
	s32 mLevel;                // _9A0, configured travel limit in levels
	s32 mLevelTable[4];        // _9A4, one level per approach direction
	s32 mElapsedFrames;        // _9B4
	XObjFloor mStackFloors[2]; // _9B8, dynamic platform floor and terminator
	f32 mTravel;               // _9F8, ten units per level
	f32 mTravelLimit;          // _9FC
	f32 mHeight;               // _A00, the stacked joint is drawn every 24 under it
	Vec mCameraTarget;         // _A04
	u8 mCameraBounded;         // _A10
	f32 mCameraMinX;           // _A14
	f32 mCameraMaxX;           // _A18
	f32 mCameraMinZ;           // _A1C
	f32 mCameraMaxZ;           // _A20
	u8 mStackAtHeight;         // _A24
	f32 mHeading;              // _A28
	u8 mPtcl;                  // _A2C, particle 165 is running
	u8 mCrankActive;           // _A2D
	u8 mStackStop;             // _A2E, waiting at a stack stop
	s32 mTurnFrames;           // _A30
	f32 mPowerScale;           // _A34
	s32 mState;                // _A38, stack (1), turn (2), or ride (3)
	AnimSfx mSfx;              // _A3C
	u8 _A4C[0xA50 - 0xA4C];    // _A4C

	XObjLeticker();

	f32 GetStackHeight() const { return 4.0f * (s32)(mTravel / 3.0f) + 0.5f; }
	s16 GetCrankSoundPitch() const { return (s16)(s32)(600.0f * (mPowerScale - 1.0f)); }
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(XObjLeticker) == 0xA40);
#else
STATIC_ASSERT(sizeof(XObjLeticker) == 0xA50);
#endif

// The animation sound list ends before the three update callbacks.
struct LetickerData {
	AnimSfxEvent mSounds[2];
	XObjLeticker::Func mStackUpdate;
	XObjLeticker::Func mTurnUpdate;
	XObjLeticker::Func mRideUpdate;
};
STATIC_ASSERT(sizeof(LetickerData) == 0x54);
extern "C" LetickerData lbl_8022A034;

#endif
