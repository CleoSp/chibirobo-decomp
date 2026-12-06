#include "game/xchr.h"
#include <math.h>
#include "game/globals.h"

// the globals label and icon ids are 2 lower in japan
#if defined(VERSION_JP)
#define DRS_LABEL(id) ((id) - 2)
#else
#define DRS_LABEL(id) (id)
#endif

// DrsMenu::vf28, the item's color, pulsing while selected
/**
 * @note Address: 0x80098204
 * @note Size: 0x1B4
 */
extern "C" u32 fn_80098204(DrsMenu* menu, s32 index)
{
	s32 red, green, blue;
	if (menu->mItems[index].mAvailable == 0) {
		blue  = 32;
		green = 32;
		red   = 32;
	} else if (menu->mMenuType == 3) {
		if (menu->mChr->mSuit == menu->mItems[index].mType) {
			red   = 50;
			green = 200;
			blue  = 200;
		} else {
			red   = 50;
			green = 150;
			blue  = 50;
		}
	} else if (index == menu->mCursorIndex && menu->mChr->mSuit == menu->mItems[index].mType) {
		red   = 200;
		green = 100;
		blue  = 150;
	} else if (index == menu->mCursorIndex) {
		red   = 200;
		green = 100;
		blue  = 100;
	} else if (menu->mChr->mSuit == menu->mItems[index].mType) {
		red   = 50;
		green = 200;
		blue  = 200;
	} else {
		red   = 50;
		green = 150;
		blue  = 50;
	}
	if (index == menu->mCursorIndex) {
		red += (s32)(25.0f * (f32)sin(1.2f * menu->mItems[index]._08) + 25.0f);
		green += (s32)(25.0f * (f32)sin(1.2f * menu->mItems[index]._08) + 25.0f);
		blue += (s32)(25.0f * (f32)sin(1.2f * menu->mItems[index]._08) + 25.0f);
	}
	return ((u32)(u8)red << 24) | ((u32)(u8)green << 16) | ((u32)(u8)blue << 8);
}
