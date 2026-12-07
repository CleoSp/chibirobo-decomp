#include "game/inventoryinternal.h"

static inline s32 FindAvailableSlot(Inventory* inventory, s16 id)
{
	s32 index = FindItem(inventory, id);
	if (index >= 0)
		return index;
	for (s32 i = 0; i < 256; ++i) {
		if (inventory->mItems[i].mCount <= 0)
			return i;
	}
	return -1;
}

/**
 * @note Address: 0x800DC9B0
 * @note Size: 0x380
 */
extern "C" s32 SetOrAddInventoryItemCount(Inventory* inventory, s16 id, s16 amount, BOOL add)
{
	s32 index = FindAvailableSlot(inventory, id);
	if (index >= 0) {
		inventory->mItems[index].mId = id;
		if (add) {
			s16 count                       = inventory->mItems[index].mCount > 0 ? inventory->mItems[index].mCount : 0;
			inventory->mItems[index].mCount = count + amount;
		} else {
			inventory->mItems[index].mCount = amount;
			// The retail routine has an empty count-register loop here.
			for (s32 i = amount; i < 10; ++i) { }
			if (amount == 0) {
				CompactSlot(inventory, index);
			}
		}

		if (amount > 0) {
			if (inventory->mItems[index].mCount > 10) {
				s16 excess                      = inventory->mItems[index].mCount;
				inventory->mItems[index].mCount = 10;
				excess -= 10;
				return excess;
			}
		}
		return 0;
	}
	return -1;
}
