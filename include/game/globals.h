#ifndef _GAME_GLOBALS_H
#define _GAME_GLOBALS_H

#include "game/cfile.h"

// the loaded globals file and its sections, class name from RTTI
class Globals {
public:
	CFile mFile;  // _00
	u8* mHeader;  // _EC
	u8* mData;    // _F0
	u8* mText;    // _F4
	u8* mScripts; // _F8
	// _FC vtable

	virtual ~Globals() { } // _08
};
STATIC_ASSERT(sizeof(Globals) == 0x100);
extern "C" Globals gGlobalScriptResources;

// the files' offsets and tables are little endian, a few record fields are native and
// don't go through this
static inline u32 ReadResourceOffset(const u8* p)
{
	return p[0] + ((u32)p[1] << 8) + ((u32)p[2] << 16) + ((u32)p[3] << 24);
}

extern "C" {
// Lookups into the global resource file.
const char* GetLocalizedPCDialogue(s32 index);
const char* GetLocalizedInterfaceText(s32 index);
u8* GetStatusOverviewDescription(s32 index);
u8* GetStatusOverviewLabel(s32 index);
u32 GetStatusIconEventFlagId(s32 index);
u8* GetStatusIconDescription(s32 index);
u8* GetStatusIconName(s32 index);
s16 GetUtilibotPrice(s32 index);
u8* GetUtilibotDescription(s32 index);
u8* GetUtilibotName(s32 index);
u8* GetPCRankingName(s32 index);
u8* GetStageDisplayName(s32 index);
u8* GetCostumeName(s32 index);
s16 GetAttachmentShopPrice(s32 index);
u8* GetAttachmentDescription(s32 index);
u8* GetAttachmentName(s32 index);
u8* GetActorName(s32 index);
u8 GetItemSoundIndex(s32 index, s32 member);
s16 GetItemHappyPointValue(s32 index);
s16 GetItemScrapValue(s32 index);
s16 GetItemShopPrice(s32 index);
s16 GetItemPickupHoldTime(s32 index);
void ClearItemFlags(s32 index, u16 mask);
void SetItemFlags(s32 index, u16 mask);
u16 GetItemFlagsMasked(s32 index, u16 mask);
u8* GetItemDescription(s32 index);
u8* GetItemName(s32 index);
u8* ResolveEventScriptOffset(u8* operand);
BOOL fn_8006E66C(u8* script);
u8* GetGlobalScriptByIndex(s32 index);
u8* GetGlobalScriptTable(s32);
u8* GetGlobalTextEntry(s32 index);
s32 GetDefaultStageIndex();
u32 GetItemReleaseSoundId(s32 index);
u32 GetMaterialSoundId(s32 index);
u32 GetPickupRewardValue(s32 index);
u32 GetStartingAttachmentLevel(s32 index);
u32 GetInteractionParameter(s32 index);
u32 GetStageEntryTimeComponent(s32 index);
u32 GetRadarParameter(s32 index);
u32 GetCopterParameter(s32 index);
u32 GetPopperParameter(s32 index);
u32 GetPlayerActionParameter(s32 index);
BOOL IsGlobalDataLoaded();
BOOL LoadGlobalResourceData();

// the language folders, "bin%s", usa and europe
extern const char* lbl_802244C8[];
extern const char* lbl_8022AE28[];
}

#endif
