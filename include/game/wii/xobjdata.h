#ifndef _GAME_WII_XOBJDATA_H
#define _GAME_WII_XOBJDATA_H

#include "revolution/mtx.h"
#include "game/wii/ut.h"

class XObj;

// a floor's edge, offsets from the object's position
struct XObjEdge {
	Vec mContactOffset; // _00
	Vec mFrom;          // _0C
	Vec mTo;            // _18
};
STATIC_ASSERT(sizeof(XObjEdge) == 0x24);

// a material color stepping towards a target, the two of them end up in CXObj's mColors. the Wii
// keeps the pair inside the object's animation queue where the GameCube XObj kept them as its own members
struct XObjColorStep {
	Vec mValue;  // _00
	Vec mTarget; // _0C
	Vec mSpeed;  // _18
};
STATIC_ASSERT(sizeof(XObjColorStep) == 0x24);

// a carried model, drawn with the object 0x13C model the spider claimed a slot for
struct CarryInfo {
	CVec mPos;        // _00
	CVec _10;         // _10, zeroed in the spider's init, never read
	f32 mAngle;       // _20
	f32 _24;          // _24, written 0 in the spider's init, never read
	s32 mState;       // _28, its anim, 1 opens, 2 follows mObj's joint, 3 closes
	u32 _2C;          // _2C, written 0 in the spider's init, never read
	CStatus32 mFlags; // _30, 1 drawn, 2 the robot was hit with it
	XObj* mObj;       // _38, the object whose joint it follows
};
STATIC_ASSERT(sizeof(CarryInfo) == 0x3C);

// one of the coins a spider knocks loose, it hops up and drops to mTarget
struct CoinBounce {
	XObj* mCoin; // _00
	Vec mPos;    // _04
	s32 mPhase;  // _10
	s32 mCount;  // _14
	Vec mTarget; // _18
};
STATIC_ASSERT(sizeof(CoinBounce) == 0x24);

// a row of gSmallSpiderStatusByStage: a small spider's flags per pool index
struct SmallSpiderStageStatus {
	CBitStatus32 mSpiders[16];
};
STATIC_ASSERT(sizeof(SmallSpiderStageStatus) == 0x80);

// one read waiting in a reader
struct XObjReadReq {
	void* mObj;  // _00, null when the slot is free
	void* mInfo; // _04
};
STATIC_ASSERT(sizeof(XObjReadReq) == 0x08);

#endif
