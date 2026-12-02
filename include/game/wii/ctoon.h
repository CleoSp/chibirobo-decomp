#ifndef _GAME_WII_CTOON_H
#define _GAME_WII_CTOON_H

#include "types.h"
#include "revolution/gx.h"

// what the ramp's texture is made from, the fields InitToonTexture (0x802BD294) stores at +0x800.
// The GameCube keeps sysdolphin's HSD_ImageDesc there, which has the same layout
struct ToonImageDesc {
	void* img_ptr;
	u16 width;
	u16 height;
	GXTexFmt format;
	u32 mipmap;
	f32 minLOD;
	f32 maxLOD;
};

// the toon ramp CGame keeps at +0x3460
struct ToonTexture {
	u16 mTexels[0x400];       // _000, 256x1 rgb565 in 4x4 tiles, only row 0 of each tile is used
	ToonImageDesc mImageDesc; // _800
};
STATIC_ASSERT(sizeof(ToonTexture) == 0x818);

// NONMATCHING: retail divides 256 by steps again inside the branch and keeps steps - 1 there,
// the source shared with the GameCube has both hoisted out of the loop
extern "C" void InitToonTexture(ToonTexture* toon, u8 min, u8 max, u8 steps);

#endif
