#include "game/xchr.h"

// DrsMenu::vf1C, puts the selected costume on, or takes the worn one off
/**
 * @note Address: 0x800984F4
 * @note Size: 0xC0
 */
extern "C" void fn_800984F4(DrsMenu* menu)
{
	s8 selectable[9] = { 0, 1, 1, 1, 1, 0, 1, 1, 1 };
	s32 type         = menu->mItems[menu->mCursorIndex].mType;
	if (selectable[type]) {
		if (type == menu->mChr->mSuit) {
			XObjChr* chr = menu->mChr;
			if (chr->mSuitChangeStep == SUIT_CHANGE_IDLE) {
				chr->mSuitRequest    = 0;
				chr->mSuitChangeStep = SUIT_CHANGE_FLASH;
			}
		} else {
			XObjChr* chr = menu->mChr;
			if (chr->mSuitChangeStep == SUIT_CHANGE_IDLE) {
				chr->mSuitRequest    = type;
				chr->mSuitChangeStep = SUIT_CHANGE_FLASH;
			}
		}
	} else {
		XObjChr* chr = menu->mChr;
		if (chr->mSuitChangeStep == SUIT_CHANGE_IDLE) {
			chr->mSuitRequest    = 0;
			chr->mSuitChangeStep = SUIT_CHANGE_FLASH;
		}
	}
}
