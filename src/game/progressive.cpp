#include "game/progressive.h"

/**
 * @note Address: 0x8001C89C
 * @note Size: 0x28
 */
extern "C" void fn_8001C89C()
{
	gVideoModePrompt.mStep            = 0;
	gVideoModePrompt._04              = -1;
	gVideoModePrompt._08              = 0.0f;
	gVideoModePrompt._10              = 0;
	gVideoModePrompt.mUseStandardMode = 0;
}
