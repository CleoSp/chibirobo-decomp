#ifndef _GAME_INVENTORYINTERNAL_H
#define _GAME_INVENTORYINTERNAL_H

#include "game/inventory.h"

static s32 FindItem(Inventory* inventory, s16 id)
{
	for (s32 i = 0; i < 256; ++i) {
		if (id == inventory->mItems[i].mId && inventory->mItems[i].mCount > 0) {
			return i;
		}
	}
	return -1;
}

static void CompactSlot(Inventory* inventory, s32 index)
{
	if (inventory->mCompact) {
		for (; index < 255; ++index) {
			inventory->mItems[index].mId    = inventory->mItems[index + 1].mId;
			inventory->mItems[index].mCount = inventory->mItems[index + 1].mCount;
		}
		inventory->mItems[index].mId    = -1;
		inventory->mItems[index].mCount = 0;
	}
}

#endif
