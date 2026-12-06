#include "game/cgame.h"
#include "game/globals.h"
#include "game/startup.h"
#include "game/xchr.h"

static inline s32 FindAttachment(const AttachmentValues* values, s32 id)
{
	for (s32 i = 0; i < (s32)ARRAY_SIZE(values->mEntries); ++i) {
		if (values->mEntries[i].mId == id)
			return i;
	}
	return -1;
}

static inline void SetAttachmentValue(AttachmentValues* values, s32 id, s32 value)
{
	s32 index = FindAttachment(values, id);
	if (index >= 0)
		values->mEntries[index].mValue = value;
}

enum ToolInventoryItem {
	ITEM_TOOTHBRUSH = 16,
	ITEM_SPOON      = 21,
	ITEM_MUG        = 22,
	ITEM_SQUIRTER   = 56,
};

// Refresh the attachments represented by items in the player's inventory.
/**
 * @note Address: 0x8009C398
 * @note Size: 0x548
 */
extern "C" void fn_8009C398(AttachmentValues* values)
{
	XObjChr* player = lbl_8025C400.mPlayer;

	// A tool being carried is available even before it enters the inventory.
	bool hasToothbrush = !(fn_800DCD30(player->mParams.mInventory.mItems, ITEM_TOOTHBRUSH) < 0 && fn_800D4F0C(&player->mLift) == 0);
	SetAttachmentValue(values, ATTACHMENT_TOOTHBRUSH, hasToothbrush);
	bool hasMug = !(fn_800DCD30(player->mParams.mInventory.mItems, ITEM_MUG) < 0 && fn_800D4D54(&player->mLift) == FALSE);
	SetAttachmentValue(values, ATTACHMENT_MUG, hasMug);
	bool hasSpoon = !(fn_800DCD30(player->mParams.mInventory.mItems, ITEM_SPOON) < 0 && fn_800D4E30(&player->mLift) == 0);
	SetAttachmentValue(values, ATTACHMENT_SPOON, hasSpoon);
	bool hasSquirter = !(fn_800DCD30(player->mParams.mInventory.mItems, ITEM_SQUIRTER) < 0 && fn_800D4C78(&player->mLift) == 0);
	SetAttachmentValue(values, ATTACHMENT_SQUIRTER, hasSquirter);
	SetAttachmentValue(values, ATTACHMENT_CLEAR_SLOT, 0);
}

// Set the initial levels for upgradeable attachments.
/**
 * @note Address: 0x8009C8E0
 * @note Size: 0x5C0
 */
extern "C" void fn_8009C8E0(AttachmentValues* values)
{
	const StartupArguments& startup = lbl_8020FBC0;
	if (IsGlobalDataLoaded()) {
		SetAttachmentValue(values, ATTACHMENT_COPTER, startup.mCopterLevel ? startup.mCopterLevel - 1 : GetStartingAttachmentLevel(0));
		SetAttachmentValue(values, ATTACHMENT_POPPER, startup.mPopperLevel ? startup.mPopperLevel - 1 : GetStartingAttachmentLevel(1));
		SetAttachmentValue(values, ATTACHMENT_RADAR, startup.mRadarLevel ? startup.mRadarLevel - 1 : GetStartingAttachmentLevel(2));
	} else {
		SetAttachmentValue(values, ATTACHMENT_COPTER, startup.mCopterLevel ? startup.mCopterLevel - 1 : 0);
		SetAttachmentValue(values, ATTACHMENT_POPPER, startup.mPopperLevel ? startup.mPopperLevel - 1 : 0);
		SetAttachmentValue(values, ATTACHMENT_RADAR, startup.mRadarLevel ? startup.mRadarLevel - 1 : 0);
	}
}
