#include "game/globals.h"
#include "game/xchr.h"

#if defined(VERSION_JP)
static const s32 EQUIPPED_COSTUME_LABEL    = 11;
static const s32 UNAVAILABLE_COSTUME_LABEL = 12;
#else
static const s32 EQUIPPED_COSTUME_LABEL    = 13;
static const s32 UNAVAILABLE_COSTUME_LABEL = 14;
#endif

/**
 * @note Address: 0x800983B8
 * @note Size: 0x64
 */
const char* DrsMenu::GetItemLabel(s32 index)
{
	if (mItems[index].mAvailable > 0) {
		if (mItems[index].mType == mChr->mSuit)
			return GetLocalizedInterfaceText(EQUIPPED_COSTUME_LABEL);
		return reinterpret_cast<const char*>(GetCostumeName(mItems[index].mType));
	}
	return GetLocalizedInterfaceText(UNAVAILABLE_COSTUME_LABEL);
}
