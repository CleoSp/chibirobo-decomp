#ifndef _GAME_WII_CAMERACOLLISIONPOLYGONS_H
#define _GAME_WII_CAMERACOLLISIONPOLYGONS_H

#include "types.h"
#include "revolution/mtx.h"

// the fifth point repeats the first so every edge is a pair
struct CamCollisionPolygon {
	Vec point[5]; // _00
};
STATIC_ASSERT(sizeof(CamCollisionPolygon) == 0x3C);

#endif
