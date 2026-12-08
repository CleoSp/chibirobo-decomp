// The vertex writes Dolphin/GX/GXFifo.h leaves out and the game or nw4r::ef uses.
#ifndef _REVOLUTION_GX_GXVERT_H
#define _REVOLUTION_GX_GXVERT_H

#include "Dolphin/GX/GXFifo.h"

static inline void GXPosition2u8(u8 x, u8 y)
{
	GXWGFifo.u8 = x;
	GXWGFifo.u8 = y;
}

#endif
