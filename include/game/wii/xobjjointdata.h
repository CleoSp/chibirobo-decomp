#ifndef _GAME_WII_XOBJJOINTDATA_H
#define _GAME_WII_XOBJJOINTDATA_H

#include "game/wii/xobjdata.h"

// an object an event tied to one of the spider's joints
struct SpiderTie {
	nw4r::g3d::ResNode mJoint; // _00
	XObj* mObj;                // _04
	Mtx mMtx;                  // _08
};
STATIC_ASSERT(sizeof(SpiderTie) == 0x38);

struct XObjJointPart {
	nw4r::g3d::ResNode mJoint; // _00
	XObj* mObj;                // _04
	Mtx mMtx;                  // _08
};
STATIC_ASSERT(sizeof(XObjJointPart) == 0x38);

#endif
