#ifndef _GAME_CPAD_H
#define _GAME_CPAD_H

#include "game/cpadone.h"

// a handle on one port of the CPadEx, what the rest of the game keeps
class CPad {
public:
	CPadOne* mPad; // _00
	// _04 vtable

	CPad(u8 port);
	virtual ~CPad() { } // _08
};
STATIC_ASSERT(sizeof(CPad) == 0x8);

#if defined(_controller_h_)
// all four ports plus the HSD pad queue and rumble lists. CGame holds the one instance,
// sysdolphin/controller.h has to come first
class CPadEx {
public:
	HSD_PadData mQueue;               // _00
	HSD_PadRumbleListData mRumble[4]; // _34
	CPadOne mPad[4];                  // _B4
	// _204 vtable

	CPadEx();
	virtual ~CPadEx() { } // _08

	void Init();
	void Update(s32 frames);
};
STATIC_ASSERT(sizeof(CPadEx) == 0x208);
#endif

#endif
