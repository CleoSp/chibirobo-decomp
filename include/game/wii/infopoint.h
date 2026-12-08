#ifndef _GAME_WII_INFOPOINT_H
#define _GAME_WII_INFOPOINT_H

// the empty destructors stay in the classes: Wii retail emits them as weak copies outside the classes' own files

#include "types.h"
#include "revolution/mtx.h"

// one of the three counters InfoScrn slides in from the left, class name from RTTI
class InfoPoint {
public:
	s32 mIndex;              // _00
	s32 mResource;           // _04
	s32 mSlideState;         // _08
	s32 mFadeState;          // _0C
	s32 mSlideDelay;         // _10
	f32 mOpacity;            // _14
	s32 mPulseFrames;        // _18
	f32 mValue[4];           // _1C, the count shown and the real one, then the box's width shown and wanted
	Vec mPos[6];             // _2C
	u8 mVisible;             // _74
	u8 mSuppressIdleDisplay; // _75
	s32 mState;              // _78
	f32 mIconAlphaScale;     // _7C
	s32 _80;                 // _80, written 0 in InitHudPointCounter, never read
	                         // _84 vtable

	virtual ~InfoPoint() { } // _08 (weak)
};
STATIC_ASSERT(sizeof(InfoPoint) == 0x88);

// the points' ids, the first is gHudMoneyCounter's. japan has two fewer before them,
// the Wii build three more
#define INFOPOINT_ID 0x99

extern "C" {
extern InfoPoint gHudMoneyCounter;
extern InfoPoint gHudHappyPointCounter;
extern InfoPoint gHudScrapCounter;

void UpdateHudPointValue(InfoPoint* point, u32 frames);
void InitHudPointCounter(InfoPoint* point, s32 index);
}

#endif
