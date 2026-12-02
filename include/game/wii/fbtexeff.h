#ifndef _GAME_WII_FBTEXEFF_H
#define _GAME_WII_FBTEXEFF_H

#include "game/wii/cgame.h"

extern "C" void ConfigureSubwindowCamera(FbSubwin* subwin, const Vec& interest, f32 angleY, f32 angleX, f32 distance, f32 fov);

STATIC_ASSERT(sizeof(CGame::FbMirrorEx) == 0x37C);

#endif
