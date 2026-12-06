#include "game/xchr.h"

// the globals label and icon ids are 2 lower in japan
#if defined(VERSION_JP)
#define DRS_LABEL(id) ((id) - 2)
#else
#define DRS_LABEL(id) (id)
#endif

/**
 * @note Address: 0x8009841C
 * @note Size: 0xB0
 */
s32 DrsMenu::GetItemIconTextureIndex(s32 index)
{
	s32 icons[9] = { DRS_LABEL(126), DRS_LABEL(98),  DRS_LABEL(100), DRS_LABEL(99), DRS_LABEL(101),
		             DRS_LABEL(126), DRS_LABEL(102), DRS_LABEL(103), DRS_LABEL(104) };
	if (index == -1)
		return DRS_LABEL(107);
	if (index == -2)
		return DRS_LABEL(109);
	if (mItems[index].mAvailable > 0)
		return icons[mItems[index].mType];
	return DRS_LABEL(105);
}

/**
 * @note Address: 0x800984CC
 * @note Size: 0x28
 */
u8 DrsMenu::IsItemEquipped(s32 index)
{
	return mItems[index].mType == mChr->mSuit;
}
