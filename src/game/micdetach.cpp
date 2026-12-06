#include "Dolphin/mic.h"
#include "game/mic.h"

extern "C" void OnMicrophoneDetached(s32 channel, s32)
{
	gMicrophoneChannels[channel].mResult = MIC_RESULT_NOCARD;
}
