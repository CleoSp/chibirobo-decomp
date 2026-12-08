#ifndef _GAME_WII_TITLEPALETTE_H
#define _GAME_WII_TITLEPALETTE_H

#include "types.h"
#include "revolution/gx.h"

struct TitlePaletteEntry {
	GXColor background; // _00
	GXColor text;       // _04
};
STATIC_ASSERT(sizeof(TitlePaletteEntry) == 0x08);

#endif
