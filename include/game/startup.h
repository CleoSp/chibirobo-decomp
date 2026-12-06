#ifndef _GAME_STARTUP_H
#define _GAME_STARTUP_H

#include "types.h"

struct StartupArguments {
	s32 mStage;         // _00, /stage:name, -1 if unspecified
	s32 mSlot;          // _04, /slot:A, 0 based, -1 if unspecified
	// A zero override uses the default level. Other values encode level + 1.
	u8 _08 : 2;            // _08, upper two bits
	u8 mCopterLevel : 2;   // _08
	u8 mPopperLevel : 2;   // _08
	u8 mRadarLevel : 2;    // _08
	u8 _09[0x20 - 0x09];  // _09
};
STATIC_ASSERT(sizeof(StartupArguments) == 0x20);

extern "C" StartupArguments lbl_8020FBC0;

#endif
