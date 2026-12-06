#include <types.h>
#include <dolphin/os.h>
#include "Dolphin/mic.h"
#include "game/mic.h"

// todo: cleanup
static inline void FreeMicrophone(MicChannel* channels)
{
	OSFree(channels[1].mBuffer);
	channels[1].mBuffer = NULL;
	channels[1].mState  = 0;
}

/**
 * @note Address: 0x8000A6D8
 * @note Size: 0x180
 */
// brings up the mic in slot b, a step per call
extern "C" void fn_8000A6D8()
{
	s32 result;
	MicChannel* channels = gMicrophoneChannels;
	switch (channels[1].mState) {
	case 0:
		if (MICProbeEx(1) == MIC_RESULT_READY)
			channels[1].mState = 1;
		break;
	case 1:
		channels[1].mBuffer = (s16*)OSAlloc(0x3000);
		result              = MICMountAsync(1, channels[1].mBuffer, 0x3000, OnMicrophoneDetached, NULL);
		switch (result) {
		case MIC_RESULT_READY:
			channels[1].mState = 2;
			break;
		case MIC_RESULT_BUSY:
			break;
		default:
			goto error;
		}
		break;
	case 2:
		result = MICGetResultCode(1);
		switch (result) {
		case MIC_RESULT_READY:
			MICGetDeviceID(1, &channels[1].mDeviceID);
			channels[1].mResult = 0;
			channels[1].mState  = 3;
			break;
		case MIC_RESULT_BUSY:
			break;
		default:
			goto error;
		}
		break;
	case 3:
		if (channels[1].mResult != 0) {
			MICUnmount(1);
			FreeMicrophone(channels);
		}
		break;
	}
	return;
error:
	switch (result) {
	case MIC_RESULT_WRONGDEVICE:
		FreeMicrophone(channels);
		break;
	case MIC_RESULT_NOCARD:
		FreeMicrophone(channels);
		break;
	}
}
