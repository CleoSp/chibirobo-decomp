#include "game/infopoint.h"
#include "game/infoscrn.h"

/**
 * @note Address: 0x80068B98
 * @note Size: 0x14
 */
extern "C" void ResumeScrapCounterPulse(InfoScrn*)
{
	lbl_803670CC.mState = 2;
}

/**
 * @note Address: 0x80068BAC
 * @note Size: 0x14
 */
extern "C" void HideScrapCounter(InfoScrn*)
{
	lbl_803670CC.mVisible = FALSE;
}

/**
 * @note Address: 0x80068BC0
 * @note Size: 0x14
 */
extern "C" void ShowScrapCounter(InfoScrn*)
{
	lbl_803670CC.mVisible = TRUE;
}

/**
 * @note Address: 0x80068BD4
 * @note Size: 0x14
 */
extern "C" void HideMoolahCounter(InfoScrn*)
{
	lbl_80366FA4.mVisible = FALSE;
}

/**
 * @note Address: 0x80068BE8
 * @note Size: 0x14
 */
extern "C" void ShowMoolahCounter(InfoScrn*)
{
	lbl_80366FA4.mVisible = TRUE;
}

/**
 * @note Address: 0x80068BFC
 * @note Size: 0x14
 */
extern "C" void HideHappyPointCounter(InfoScrn*)
{
	lbl_80367038.mVisible = FALSE;
}

/**
 * @note Address: 0x80068C10
 * @note Size: 0x14
 */
extern "C" void ShowHappyPointCounter(InfoScrn*)
{
	lbl_80367038.mVisible = TRUE;
}
