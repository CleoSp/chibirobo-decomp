#ifndef _GAME_WII_XPAD_H
#define _GAME_WII_XPAD_H

#include "game/wii/cpad.h"

// chibi robo's pad, a CPadOne with a little more. XObjChr has one at _18BE8
// (its vptr stays at the end of CPadOne, 0x12A4)
class XPad : public CPadOne {
public:
	// _00-_12A8 = CPadOne
	BOOL mReset; // _12A8, set when chibi robo is reset

	XPad();          // 0x800C0E98, defined in xobj_ut.cpp
	virtual ~XPad(); // _08, defined in xobj_ut.cpp
};
STATIC_ASSERT(sizeof(XPad) == 0x12B0);

#endif
