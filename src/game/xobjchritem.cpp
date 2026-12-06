#include "game/xobjchrsuit.h"

/**
 * @note Address: 0x800B8EC4
 * @note Size: 0x270
 */
// loads the item he's asked to hold, true once it's ready
extern "C" BOOL fn_800B8EC4(XObjChr* chr)
{
	if (chr->mSuitLoad == 0)
		chr->mSuitLoad = 1;
	if (chr->mSuit != chr->mSuitRequest) {
		chr->mSuitChangeStep = SUIT_CHANGE_FLASH;
		chr->mSuit           = chr->mSuitRequest;
	}
	if (LoadSuitAssets(chr)) {
		chr->mSuitChangeStep = SUIT_CHANGE_IDLE;
		fn_800B7D54(chr);
		return TRUE;
	}
	return FALSE;
}
