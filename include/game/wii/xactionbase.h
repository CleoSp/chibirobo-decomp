#ifndef _GAME_WII_XACTIONBASE_H
#define _GAME_WII_XACTIONBASE_H

#include "game/wii/xobjdata.h"

class XObjChr;

class XAction {
public:
	XObjChr* mOwner; // _00
	s32 mState;      // _04, 0 while idle
	                 // _08 vtable

	virtual void Init(XObjChr* owner); // _08
	virtual void Reset();              // _0C, GameCube 0x800BB708

	s32 mMoveDirection; // _0C
	CVec mTargetOffset; // _10, push keeps the offset to its target here
	XObj* mTarget;      // _20
	s32 mTargetState;   // _24
	s32 mTargetFloor;   // _28, the selected floor when the target was picked

	bool IsState(s32 state) const { return mState == state; }

	void SetTarget(XObj* target)
	{
		mTarget      = target;
		mTargetFloor = mTarget->mSelectedFloorIndex;
	}
};
STATIC_ASSERT(sizeof(XAction) == 0x2C);

#endif
