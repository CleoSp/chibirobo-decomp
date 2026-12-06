#include "Dolphin/mic.h"
#include "game/mic.h"

extern "C" {
MicChannel gMicrophoneChannels[2] = {
	{ MIC_RESULT_NOCARD, 0, 0, NULL },
	{ MIC_RESULT_NOCARD, 0, 0, NULL },
};
s32 gMicSamplePhaseSteps[3] = { 22557, 22559, 22561 };
s32 gMicBufferThresholds[3] = { 80, 160, 240 };
}
