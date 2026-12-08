#include "game/wii/cgame.h"
#include "game/wii/xobjchr.h"
#include "game/wii/inventory.h"

/**
 * @note Address: 0x80113394
 * @note Size: 0xF0
 */
extern "C" void ResetPlayerStats(Params* stats)
{
	stats->mExperience = 0;
	stats->mLevel      = 0;
	stats->mRank       = 1000000; // rank counts down from the max
	stats->mMaxBattery = 80.0f;   // a fresh battery
	stats->mBattery    = stats->mMaxBattery;
	stats->mMoney      = 0;
	stats->mScrap      = 0;
	stats->_1C[0]      = 0;
	stats->_1C[1]      = 0;
	stats->_1C[2]      = 0;
	stats->_1C[3]      = 0;
	stats->_1C[4]      = 0;
	stats->_1C[5]      = 0;
	stats->_1C[6]      = 0;
	stats->_1C[7]      = 0;
	for (u32 i = 0; i < 256; ++i) {
		stats->mInventory.mItems[i].mId    = -1;
		stats->mInventory.mItems[i].mCount = 0;
	}
	stats->mInventory.mCompact = 1;
}

/**
 * @note Address: 0x80113484
 * @note Size: 0x94
 */
extern "C" void AdjustPlayerExperience(Params* stats, s32 delta)
{
	stats->mExperience += delta;
	if (stats->mExperience < 0)
		stats->mExperience = 0;
	if (stats->mExperience > 99999)
		stats->mExperience = 99999;
	if (delta != 0) {
		InfoScrn_OnPlayerExperienceChanged(&gGame.mInfoScrn, delta);
		SpawnPlayerPointParticles(gGame.GetPlayer(), 0, delta);
	}
}

/**
 * @note Address: 0x80113518
 * @note Size: 0x98
 */
extern "C" void AdjustPlayerLevel(Params* stats, s32 delta)
{
	stats->mLevel += delta;
	if (stats->mLevel < 0)
		stats->mLevel = 0;
	if (stats->mLevel > 30)
		stats->mLevel = 30;
	if (delta != 0) {
		InfoScrn_OnPlayerLevelChanged(&gGame.mInfoScrn, stats->mLevel + 1);
		SpawnPlayerPointParticles(gGame.GetPlayer(), 1, stats->mLevel + 1);
	}
}

/**
 * @note Address: 0x801135B0
 * @note Size: 0x38
 */
extern "C" void AddPlayerRank(Params* stats, s32 delta)
{
	stats->mRank += delta;
	if (stats->mRank < 1)
		stats->mRank = 1;
	if (stats->mRank > 1000000)
		stats->mRank = 1000000;
}

/**
 * @note Address: 0x801135E8
 * @note Size: 0x58
 */
extern "C" void AdjustPlayerMoney(Params* stats, s32 delta)
{
	stats->mMoney += delta;
	if (stats->mMoney < 0)
		stats->mMoney = 0;
	if (stats->mMoney > 99999)
		stats->mMoney = 99999;
	if (delta != 0)
		SpawnPlayerPointParticles(gGame.GetPlayer(), 2, delta);
}

/**
 * @note Address: 0x80113640
 * @note Size: 0x58
 */
extern "C" void AddPlayerScrap(Params* stats, s32 delta)
{
	stats->mScrap += delta;
	if (stats->mScrap < 0)
		stats->mScrap = 0;
	if (stats->mScrap > 99999) // the 5-digit cap
		stats->mScrap = 99999;
	if (delta != 0)
		SpawnPlayerPointParticles(gGame.GetPlayer(), 3, delta); // type 3 is the scrap particle
}

/**
 * @note Address: 0x80113698
 * @note Size: 0x13C
 */
extern "C" s32 GetOwnedInventoryItemCount(Params* stats, s16 id)
{
	s32 index = FindOwnedInventoryItemIndex(stats->mInventory.mItems, id);
	return index >= 0 ? stats->mInventory.mItems[index].mCount : 0;
}

/**
 * @note Address: 0x801137D4
 * @note Size: 0x13C
 */
extern "C" s32 FindOwnedInventoryItemIndex(InventoryItem* entries, s16 id)
{
	for (u32 i = 0; i < 256; ++i) {
		if (id == entries[i].mId && entries[i].mCount > 0)
			return i;
	}
	return -1;
}

// todo: cleanup
static inline s32 FindItem(Inventory* inventory, s16 id)
{
	for (s32 i = 0; i < 256; ++i) {
		if (id == inventory->mItems[i].mId && inventory->mItems[i].mCount > 0)
			return i;
	}
	return -1;
}

// todo: cleanup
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

// todo: cleanup
static inline void CompactSlot(Inventory* inventory, s32 index)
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

/**
 * @note Address: 0x80113910
 * @note Size: 0x3F4
 */
extern "C" s32 SetOrAddInventoryItemCount(Inventory* inventory, s16 id, s16 amount, BOOL add)
{
	s32 index = FindAvailableSlot(inventory, id);
	if (index >= 0) {
		inventory->mItems[index].mId = id;
		if (add) {
			s16 count                       = inventory->mItems[index].mCount;
			count                           = count > 0 ? count : 0;
			inventory->mItems[index].mCount = count + amount;
		} else {
			inventory->mItems[index].mCount = amount;
			if (amount == 0)
				CompactSlot(inventory, index);
		}
		if (amount > 0 && inventory->mItems[index].mCount > 10) {
			s16 excess                      = inventory->mItems[index].mCount - 10;
			inventory->mItems[index].mCount = 10;
			return excess;
		}
		return 0;
	}
	return -1;
}

// moves past a shifted slot even when the next one is empty too
/**
 * @note Address: 0x80113D04
 * @note Size: 0x2EC
 */
extern "C" s32 RemoveInventoryItemCount(Inventory* inventory, s16 id, s32 amount)
{
	s32 index = FindItem(inventory, id);
	if (index >= 0) {
		// NONMATCHING: retail reloads mCount (lha) for the subtraction instead of
		// reusing the > 0 check's value; every honest spelling folds the two loads.
		if (inventory->mItems[index].mCount > 0) {
			s16 count = inventory->mItems[index].mCount - amount;
			if (count < 0)
				count = 0;
			inventory->mItems[index].mCount = count;
			if (count == 0)
				CompactSlot(inventory, index);
			return 0;
		}
	}
	return 0;
}

/**
 * @note Address: 0x80113FF0
 * @note Size: 0x1D0
 */
extern "C" void CompactInventory(Inventory* inventory)
{
	for (s32 i = 0; i < 255; ++i) {
		if (inventory->mItems[i].mCount <= 0)
			CompactSlot(inventory, i);
	}
}
