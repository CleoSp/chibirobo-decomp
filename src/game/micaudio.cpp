#include "Dolphin/m2s.h"
#include "game/mic.h"
#include <dolphin/os.h>
#include <string.h>

extern "C" {
s32 gMicObjectPeak;
s32 gMicMeterPeak;
s16* gMicDMABuffers[2];
u8 gMicDMABufferIndex;
u32 gMicSamplePhase[2];
void (*gPreviousAudioDMACallback)();
}

static const u32 sMicDMABufferBytes = 0x280;

extern "C" void ProcessMicrophoneSamples(s16* buffer)
{
	s32 count;
	s32 step;
	u32 nextPhase;

	memset(buffer, 0, sMicDMABufferBytes);
	u32* samplePhase = &gMicSamplePhase[M2SGetActiveChannel()];
	s32 remaining    = M2SGetSamplesLeft();
	if (remaining < 0) {
		*samplePhase = 0;
	} else if (remaining >= gMicBufferThresholds[0]) {
		if (remaining < gMicBufferThresholds[1]) {
			step = gMicSamplePhaseSteps[0];
		} else if (remaining < gMicBufferThresholds[2]) {
			step = gMicSamplePhaseSteps[1];
		} else {
			step = gMicSamplePhaseSteps[2];
		}

		// The stream keeps a 16.16 sample position for each channel.
		nextPhase = *samplePhase;
		nextPhase += step * 159;
		count = nextPhase >> 16;
		s16* samples;
		M2SGetSamples(&samples, count + 4);
		s16* sample = samples;
		for (s32 i = 0; i < count + 4; ++i) {
			s32 value = *sample;
			if (value > gMicMeterPeak) {
				gMicMeterPeak = value;
			}
			if (value > 1000 && value > gMicObjectPeak) {
				gMicObjectPeak = value;
			}
			++sample;
		}
		nextPhase += step;
		*samplePhase = nextPhase & 0xFFFF;
		M2SAdvanceBuffer(nextPhase >> 16);
	}
}

extern "C" void OnMicAudioDMA()
{
	gPreviousAudioDMACallback();
	ProcessMicrophoneSamples(gMicDMABuffers[gMicDMABufferIndex]);
	DCFlushRange(gMicDMABuffers[gMicDMABufferIndex], sMicDMABufferBytes);
	gMicDMABufferIndex ^= 1;
}
