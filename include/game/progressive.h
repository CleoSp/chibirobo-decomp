#ifndef _GAME_PROGRESSIVE_H
#define _GAME_PROGRESSIVE_H

#include "types.h"

struct VideoModePrompt {
	s32 mStep;            // _00, prompt state
	s32 _04;              // _04
	f32 _08;              // _08
	f32 mAlpha;           // _0C, opacity
	s32 _10;              // _10
	s32 mUseStandardMode; // _14, selection
};
STATIC_ASSERT(sizeof(VideoModePrompt) == 0x18);

extern "C" VideoModePrompt gVideoModePrompt;

extern "C" void DrawScanModePrompt();

#endif
