#include "game/cgame.h"
#include "game/infoscrn.h"

extern "C" s32 CmdGetTimer(s32, s32, s32*)
{
	return InfoScrn_GetTimerHundredths(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn));
}

extern "C" s32 CmdSetTimer(s32, s32, s32* args)
{
	InfoScrn_SetTimerHundredths(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn), args[0]);
	return 0;
}

extern "C" s32 CmdSetTimerRunning(s32, s32, s32* args)
{
	if (args[0] != 0) {
		InfoScrn_StartTimer(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn));
	} else {
		InfoScrn_StopTimer(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn));
	}
	return 0;
}

extern "C" s32 CmdShowTimer(s32, s32, s32* args)
{
	if (args[0] != 0) {
		InfoScrn_ApplyTimerHudCommand(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn), TRUE, 1);
	} else {
		InfoScrn_ApplyTimerHudCommand(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn), FALSE, 1);
	}
	return 0;
}
