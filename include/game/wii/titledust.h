#ifndef _GAME_WII_TITLEDUST_H
#define _GAME_WII_TITLEDUST_H

#include "types.h"

// one mote of dust drifting over the menu
struct TitleDust {
	u32 mState;  // _00
	s32 mTimer;  // _04
	f32 mX;      // _08
	f32 mY;      // _0C
	f32 mSpeedX; // _10
	f32 mSpeedY; // _14
};
STATIC_ASSERT(sizeof(TitleDust) == 0x18);

#endif
