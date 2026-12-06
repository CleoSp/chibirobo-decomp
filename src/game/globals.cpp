#include "Version.h"
#include "game/globals.h"
#include "game/cgame.h"
#include "game/stage.h"
#include <stdio.h>

extern "C" {
#if defined(VERSION_JP)
extern const char* gJapanesePCDialogue[];
extern const char* gJapaneseInterfaceText[];
#else
extern const char** gPCDialogueByLanguage[];
extern const char** gInterfaceTextByLanguage[];
#endif
}

// Byte offsets of the table pointers in the globals data header.
enum {
	GLOBAL_ITEMS            = 0x28,
	GLOBAL_ACTOR_NAMES      = 0x2C,
	GLOBAL_ATTACHMENTS      = 0x30,
	GLOBAL_COSTUME_NAMES    = 0x34,
	GLOBAL_STAGE_NAMES      = 0x38,
	GLOBAL_PC_RANKING_NAMES = 0x44,
	GLOBAL_UTILIBOTS        = 0x48,
	GLOBAL_STATUS_ICONS     = 0x4C,
	GLOBAL_STATUS_OVERVIEW  = 0x50,
};

// an entry of one of the data part's tables, the table offsets sit at the start of it

static u8* ResourceField(s32 table, s32 index, s32 stride, s32 member)
{
	u8* data = gGlobalScriptResources.mData;
	return data + ReadResourceOffset(data + table) + member + index * stride;
}

// the same, through an offset the entry holds
static u8* ResourcePointer(s32 table, s32 index, s32 stride, s32 member)
{
	u8* data   = gGlobalScriptResources.mData;
	u8* record = data + ReadResourceOffset(data + table) + index * stride;
	return data + ReadResourceOffset(record + member);
}

/**
 * @note Address: 0x8006DBC8
 * @note Size: 0x28
 */
extern "C" const char* GetLocalizedPCDialogue(s32 index)
{
#if defined(VERSION_JP)
	return gJapanesePCDialogue[index];
#else
	return gPCDialogueByLanguage[lbl_8025C400.mLanguage][index];
#endif
}

/**
 * @note Address: 0x8006DBF0
 * @note Size: 0x28
 */
extern "C" const char* GetLocalizedInterfaceText(s32 index)
{
#if defined(VERSION_JP)
	return gJapaneseInterfaceText[index];
#else
	return gInterfaceTextByLanguage[lbl_8025C400.mLanguage][index];
#endif
}

/**
 * @note Address: 0x8006DC18
 * @note Size: 0x74
 */
extern "C" u8* GetStatusOverviewDescription(s32 index)
{
	return ResourcePointer(GLOBAL_STATUS_OVERVIEW, index, 8, 4);
}

/**
 * @note Address: 0x8006DC8C
 * @note Size: 0x70
 */
extern "C" u8* GetStatusOverviewLabel(s32 index)
{
	return ResourcePointer(GLOBAL_STATUS_OVERVIEW, index, 8, 0);
}

/**
 * @note Address: 0x8006DCFC
 * @note Size: 0x48
 */
extern "C" u32 GetStatusIconEventFlagId(s32 index)
{
	return *(u32*)(ResourceField(GLOBAL_STATUS_ICONS, index, 12, 8));
}

/**
 * @note Address: 0x8006DD44
 * @note Size: 0x74
 */
extern "C" u8* GetStatusIconDescription(s32 index)
{
	return ResourcePointer(GLOBAL_STATUS_ICONS, index, 12, 4);
}

/**
 * @note Address: 0x8006DDB8
 * @note Size: 0x70
 */
extern "C" u8* GetStatusIconName(s32 index)
{
	return ResourcePointer(GLOBAL_STATUS_ICONS, index, 12, 0);
}

/**
 * @note Address: 0x8006DE28
 * @note Size: 0x48
 */
extern "C" s16 GetUtilibotPrice(s32 index)
{
	return *(s16*)(ResourceField(GLOBAL_UTILIBOTS, index, 12, 8));
}

/**
 * @note Address: 0x8006DE70
 * @note Size: 0x74
 */
extern "C" u8* GetUtilibotDescription(s32 index)
{
	return ResourcePointer(GLOBAL_UTILIBOTS, index, 12, 4);
}

/**
 * @note Address: 0x8006DEE4
 * @note Size: 0x70
 */
extern "C" u8* GetUtilibotName(s32 index)
{
	return ResourcePointer(GLOBAL_UTILIBOTS, index, 12, 0);
}

/**
 * @note Address: 0x8006DF54
 * @note Size: 0x70
 */
extern "C" u8* GetPCRankingName(s32 index)
{
	return ResourcePointer(GLOBAL_PC_RANKING_NAMES, index, 4, 0);
}

/**
 * @note Address: 0x8006DFC4
 * @note Size: 0x70
 */
extern "C" u8* GetStageDisplayName(s32 index)
{
	return ResourcePointer(GLOBAL_STAGE_NAMES, index, 8, 0);
}

/**
 * @note Address: 0x8006E034
 * @note Size: 0x70
 */
extern "C" u8* GetCostumeName(s32 index)
{
	return ResourcePointer(GLOBAL_COSTUME_NAMES, index, 4, 0);
}

/**
 * @note Address: 0x8006E0A4
 * @note Size: 0x48
 */
extern "C" s16 GetAttachmentShopPrice(s32 index)
{
	return *(s16*)(ResourceField(GLOBAL_ATTACHMENTS, index, 12, 8));
}

/**
 * @note Address: 0x8006E0EC
 * @note Size: 0x74
 */
extern "C" u8* GetAttachmentDescription(s32 index)
{
	return ResourcePointer(GLOBAL_ATTACHMENTS, index, 12, 4);
}

/**
 * @note Address: 0x8006E160
 * @note Size: 0x70
 */
extern "C" u8* GetAttachmentName(s32 index)
{
	return ResourcePointer(GLOBAL_ATTACHMENTS, index, 12, 0);
}

/**
 * @note Address: 0x8006E1D0
 * @note Size: 0x70
 */
extern "C" u8* GetActorName(s32 index)
{
	return ResourcePointer(GLOBAL_ACTOR_NAMES, index, 4, 0);
}

/**
 * @note Address: 0x8006E240
 * @note Size: 0x4C
 */
extern "C" u8 GetItemSoundIndex(s32 index, s32 member)
{
	return ResourceField(GLOBAL_ITEMS, index, 20, 18)[member];
}

/**
 * @note Address: 0x8006E28C
 * @note Size: 0x48
 */
extern "C" s16 GetItemHappyPointValue(s32 index)
{
	return *(s16*)(ResourceField(GLOBAL_ITEMS, index, 20, 16));
}

/**
 * @note Address: 0x8006E2D4
 * @note Size: 0x48
 */
extern "C" s16 GetItemScrapValue(s32 index)
{
	return *(s16*)(ResourceField(GLOBAL_ITEMS, index, 20, 14));
}

/**
 * @note Address: 0x8006E31C
 * @note Size: 0x48
 */
extern "C" s16 GetItemShopPrice(s32 index)
{
	return *(s16*)(ResourceField(GLOBAL_ITEMS, index, 20, 12));
}

/**
 * @note Address: 0x8006E364
 * @note Size: 0x48
 */
extern "C" s16 GetItemPickupHoldTime(s32 index)
{
	return *(s16*)(ResourceField(GLOBAL_ITEMS, index, 20, 10));
}

/**
 * @note Address: 0x8006E3AC
 * @note Size: 0x50
 */
extern "C" void ClearItemFlags(s32 index, u16 mask)
{
	u16* flags = (u16*)(ResourceField(GLOBAL_ITEMS, index, 20, 8));
	*flags &= ~mask;
}

/**
 * @note Address: 0x8006E3FC
 * @note Size: 0x50
 */
extern "C" void SetItemFlags(s32 index, u16 mask)
{
	u16* flags = (u16*)(ResourceField(GLOBAL_ITEMS, index, 20, 8));
	*flags |= mask;
}

/**
 * @note Address: 0x8006E44C
 * @note Size: 0x50
 */
extern "C" u16 GetItemFlagsMasked(s32 index, u16 mask)
{
	return *(u16*)(ResourceField(GLOBAL_ITEMS, index, 20, 8)) & mask;
}

/**
 * @note Address: 0x8006E49C
 * @note Size: 0x74
 */
extern "C" u8* GetItemDescription(s32 index)
{
	return ResourcePointer(GLOBAL_ITEMS, index, 20, 4);
}

/**
 * @note Address: 0x8006E510
 * @note Size: 0x70
 */
extern "C" u8* GetItemName(s32 index)
{
	return ResourcePointer(GLOBAL_ITEMS, index, 20, 0);
}

static BOOL IsGlobalScript(const u8* script)
{
	bool inside = false;
	if (script >= gGlobalScriptResources.mScripts
	    && script < gGlobalScriptResources.mScripts + ReadResourceOffset(gGlobalScriptResources.mHeader + 0x14)) {
		inside = true;
	}
	return inside != false;
}

// script offsets count from the buffer the operand is in, the globals file or the stage's, 0 is none
/**
 * @note Address: 0x8006E580
 * @note Size: 0xEC
 */
extern "C" u8* ResolveEventScriptOffset(u8* operand)
{
	if (IsGlobalScript(operand)) {
		u32 offset = ReadResourceOffset(operand);
		return offset == 0 ? NULL : gGlobalScriptResources.mScripts + offset;
	}
	u32 offset = ReadResourceOffset(operand);
	return offset == 0 ? NULL : (u8*)gStageResources.mDataFile.mBuffer + offset;
}

/**
 * @note Address: 0x8006E66C
 * @note Size: 0x68
 */
extern "C" BOOL fn_8006E66C(u8* script)
{
	return IsGlobalScript(script);
}

extern "C" s32 gGlobalTextIdRemap[];

// Byte offsets of the table pointers in the globals data header.
enum {
	GLOBAL_PLAYER_ACTION_PARAMS = 0x00,
	GLOBAL_POPPER_PARAMS        = 0x04,
	GLOBAL_COPTER_PARAMS        = 0x08,
	GLOBAL_RADAR_PARAMS         = 0x0C,
	GLOBAL_STAGE_ENTRY_TIMES    = 0x10,
	GLOBAL_INTERACTION_PARAMS   = 0x14,
	GLOBAL_ATTACHMENT_LEVELS    = 0x18,
	GLOBAL_PICKUP_REWARDS       = 0x1C,
	GLOBAL_MATERIAL_SOUNDS      = 0x20,
	GLOBAL_ITEM_RELEASE_SOUNDS  = 0x24,
};

/**
 * @note Address: 0x8006E6D4
 * @note Size: 0x50
 */
extern "C" u8* GetGlobalScriptByIndex(s32 index)
{
	u32 offset = ReadResourceOffset(gGlobalScriptResources.mScripts + index * sizeof(u32));
	return offset == 0 ? NULL : gGlobalScriptResources.mScripts + offset;
}

/**
 * @note Address: 0x8006E724
 * @note Size: 0x10
 */
extern "C" u8* GetGlobalScriptTable(s32)
{
	return gGlobalScriptResources.mScripts;
}

// a text entry, ids from 10000 go through a remap table first
/**
 * @note Address: 0x8006E734
 * @note Size: 0x88
 */
extern "C" u8* GetGlobalTextEntry(s32 index)
{
	if (index >= 10000) {
		index = gGlobalTextIdRemap[index - 10000];
		if (index < 0)
			return NULL;
	}
	u8* text  = gGlobalScriptResources.mText;
	u8* entry = text + index * 4;
	if (*(u32*)entry != 0)
		return text + ReadResourceOffset(entry);
	return NULL;
}

/**
 * @note Address: 0x8006E7BC
 * @note Size: 0x40
 */
extern "C" s32 GetDefaultStageIndex()
{
	u64 flags = lbl_8025C400.mStatus.mFlags;
	if (flags & 0x8000000000000ULL)
		return 0;
	return 14;
}

/**
 * @note Address: 0x8006E7FC
 * @note Size: 0x6C
 */
extern "C" u32 GetItemReleaseSoundId(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_ITEM_RELEASE_SOUNDS, index, 4, 0));
}

/**
 * @note Address: 0x8006E868
 * @note Size: 0x6C
 */
extern "C" u32 GetMaterialSoundId(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_MATERIAL_SOUNDS, index, 4, 0));
}

/**
 * @note Address: 0x8006E8D4
 * @note Size: 0x6C
 */
extern "C" u32 GetPickupRewardValue(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_PICKUP_REWARDS, index, 4, 0));
}

/**
 * @note Address: 0x8006E940
 * @note Size: 0x6C
 */
extern "C" u32 GetStartingAttachmentLevel(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_ATTACHMENT_LEVELS, index, 4, 0));
}

/**
 * @note Address: 0x8006E9AC
 * @note Size: 0x6C
 */
extern "C" u32 GetInteractionParameter(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_INTERACTION_PARAMS, index, 4, 0));
}

/**
 * @note Address: 0x8006EA18
 * @note Size: 0x6C
 */
extern "C" u32 GetStageEntryTimeComponent(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_STAGE_ENTRY_TIMES, index, 4, 0));
}

/**
 * @note Address: 0x8006EA84
 * @note Size: 0x6C
 */
extern "C" u32 GetRadarParameter(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_RADAR_PARAMS, index, 4, 0));
}

/**
 * @note Address: 0x8006EAF0
 * @note Size: 0x6C
 */
extern "C" u32 GetCopterParameter(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_COPTER_PARAMS, index, 4, 0));
}

/**
 * @note Address: 0x8006EB5C
 * @note Size: 0x6C
 */
extern "C" u32 GetPopperParameter(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_POPPER_PARAMS, index, 4, 0));
}

/**
 * @note Address: 0x8006EBC8
 * @note Size: 0x6C
 */
extern "C" u32 GetPlayerActionParameter(s32 index)
{
	return ReadResourceOffset(ResourceField(GLOBAL_PLAYER_ACTION_PARAMS, index, 4, 0));
}

/**
 * @note Address: 0x8006EC34
 * @note Size: 0x1C
 */
extern "C" BOOL IsGlobalDataLoaded()
{
	return gGlobalScriptResources.mFile.mBuffer != NULL;
}

extern "C" const char* gGlobalResourceFileName;

// reads the globals file and finds its three parts
/**
 * @note Address: 0x8006EC50
 * @note Size: 0x140
 */
extern "C" BOOL LoadGlobalResourceData()
{
#if defined(VERSION_JP)
	const char* path = gGlobalResourceFileName;
#else
	char path[0x40];
#if defined(VERSION_PAL)
	sprintf(path, "bin%s/%s", lbl_8022AE28[lbl_8025C400.mLanguage], gGlobalResourceFileName);
#else
	sprintf(path, "bin%s/%s", lbl_802244C8[lbl_8025C400.mLanguage], gGlobalResourceFileName);
#endif
#endif
	CFile* file = &gGlobalScriptResources.mFile;
	if (file->ReadEx(path, 0, 0)) {
		gGlobalScriptResources.mFile.CloseHandle();
		gGlobalScriptResources.mHeader  = static_cast<u8*>(gGlobalScriptResources.mFile.mBuffer);
		u8* header                      = gGlobalScriptResources.mHeader;
		gGlobalScriptResources.mData    = header + ReadResourceOffset(header) + 0x18;
		gGlobalScriptResources.mText    = header + ReadResourceOffset(header + 8) + 0x18;
		gGlobalScriptResources.mScripts = header + ReadResourceOffset(header + 16) + 0x18;
		return TRUE;
	}
	return FALSE;
}
