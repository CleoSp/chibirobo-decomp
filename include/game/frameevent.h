#ifndef GAME_FRAMEEVENT_H
#define GAME_FRAMEEVENT_H

#include "types.h"

struct FrameEvent;

// the frame pair fn_800A7E1C steps, XObjChr _94F8
struct FrameEventTime {
	f32 mFrame;     // _00
	f32 mLastFrame; // _04
};

// a frame window check, 1 starts the event, -1 stops it, 0 leaves it
typedef s32 (*FrameEventFunc)(const u32* aobjFlags, const FrameEventTime* time, const FrameEvent* event);

// one entry of an anim's frame event table, like lbl_80226324
struct FrameEvent {
	s32 mAnim;          // _00
	f32 mStart;         // _04
	f32 mEnd;           // _08
	FrameEventFunc _0C; // _0C
	FrameEventFunc _10; // _10
	s32 mId;            // _14, a sound or particle
};
STATIC_ASSERT(sizeof(FrameEvent) == 0x18);

#endif
