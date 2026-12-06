extern "C" {
#include <sysdolphin/controller.h>
}
#include "game/cpad.h"
extern "C" {
#include <sysdolphin/video.h>
}

/**
 * @note Address: 0x8019E3F0
 * @note Size: 0x20
 */
static void PadRetraceCallback(u32)
{
	HSD_PadRenewRawStatus();
}

/**
 * @note Address: 0x8019E410
 * @note Size: 0x80
 */
void CPadEx::Update(s32 frames)
{
	HSD_PadRenewMasterStatus();
	HSD_PadRenewCopyStatus();
	for (u8 i = 0; i < 4; i++) {
		mPad[i].Update(frames);
	}
}

/**
 * @note Address: 0x8019E490
 * @note Size: 0xE0
 */
void CPadEx::Init()
{
	HSD_PadInit(1, &mQueue, 4, mRumble);
	HSD_PadLibData.adc_type            = 0;
	HSD_PadLibData.adc_th              = 50;
	HSD_PadLibData.adc_angle           = 0.5235988f; // 30 degrees
	HSD_PadLibData.clamp_stickType     = 0;
	HSD_PadLibData.clamp_stickShift    = 1;
	HSD_PadLibData.clamp_stickMax      = 80;
	HSD_PadLibData.clamp_stickMin      = 10;
	HSD_PadLibData.scale_stick         = 70;
	HSD_PadLibData.clamp_analogLRShift = 1;
	HSD_PadLibData.clamp_analogLRMax   = 200;
	HSD_PadLibData.clamp_analogLRMin   = 10;
	HSD_PadLibData.scale_analogLR      = 190;
	SetPadQueueType(1);
	HSD_VISetUserPostRetraceCallback(PadRetraceCallback);
	for (int i = 0; i < 4; i++) {
		mPad[i].Init(i);
	}
}
