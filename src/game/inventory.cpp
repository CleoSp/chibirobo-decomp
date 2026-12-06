#include "game/inventoryinternal.h"

// moves past a shifted slot even when the next one is empty too
/**
 * @note Address: 0x800DC62C
 * @note Size: 0x128
 */
extern "C" void CompactInventory(Inventory* inventory)
{
	for (s32 i = 0; i < 255; ++i) {
		if (inventory->mItems[i].mCount <= 0) {
			CompactSlot(inventory, i);
		}
	}
}

/**
 * @note Address: 0x800DC754
 * @note Size: 0x25C
 */
extern "C" s32 RemoveInventoryItemCount(Inventory* inventory, s16 id, s32 amount)
{
	s32 index = FindItem(inventory, id);
	if (index >= 0) {
		if (inventory->mItems[index].mCount > 0) {
			s16 count = inventory->mItems[index].mCount - amount;
			if (count < 0) {
				count = 0;
			}
			inventory->mItems[index].mCount = count;
			if (count == 0) {
				CompactSlot(inventory, index);
			}
			return 0;
		}
	}
	return 0;
}
