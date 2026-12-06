#include "game/stage.h"
#include "game/globals.h"
#include "game/cgame.h"
#include "Dolphin/mtx.h"
#include "game/ut.h"
#include "Dolphin/GX/GXTypes.h"
#include <string.h>

extern "C" {
extern s32 lbl_80215050[];
extern UnkStageObj lbl_80212D88[];
extern UnkStageObj spawnTable[];
extern UnkObjData objTable[];
extern UnkObjData objTableEx[];
extern u8 lbl_80216C30[];
BOOL fn_8001F97C(XSound* sound, s32 stage);
}

/**
 * @note Address: 0x8006ED90
 * @note Size: 0x24
 */
extern "C" s32 fn_8006ED90(s32 index)
{
	if (index < 0)
		return -1;
	return lbl_80215050[index];
}

/**
 * @note Address: 0x8006EDB4
 * @note Size: 0x14
 */
extern "C" UnkStageObj* fn_8006EDB4(s32 index)
{
	return &lbl_80212D88[index];
}

/**
 * @note Address: 0x8006EDC8
 * @note Size: 0x14
 */
extern "C" UnkStageObj* GetSpawnData(s32 index)
{
	return &spawnTable[index];
}

/**
 * @note Address: 0x8006EDDC
 * @note Size: 0x3C
 */
extern "C" UnkObjData* GetObjData(CoordInfo* info)
{
	s32 index = info->_00->_00;
	if (index >= 10000)
		return &objTableEx[index - 10000];
	return &objTable[index];
}

/**
 * @note Address: 0x8006EE18
 * @note Size: 0xC
 */
extern "C" void* fn_8006EE18()
{
	return lbl_80216C30;
}

/**
 * @note Address: 0x8006EE24
 * @note Size: 0x514
 */
extern "C" BOOL fn_8006EE24(Stage* stage, s32 index)
{
	switch (stage->mState) {
	case 0: {
#if defined(VERSION_JP)
		strcpy(stage->mDataPath, fn_801911B4("bin/%s.bin", stageTable[index].fileName));
#elif defined(VERSION_PAL)
		StageDesc* desc = &stageTable[index];
		strcpy(stage->mDataPath, fn_801911B4("bin%s/%s.bin", lbl_8022AE28[lbl_8025C400.mLanguage], desc->fileName));
#else
		strcpy(stage->mDataPath, fn_801911B4("bin%s/%s.bin", lbl_802244C8[lbl_8025C400.mLanguage], stageTable[index].fileName));
#endif
#if defined(VERSION_PAL)
		strcpy(stage->mModulePath, fn_801911B4("rel/%s%s.rel", desc->moduleName, ""));
#else
		strcpy(stage->mModulePath, fn_801911B4("rel/%s%s.rel", stageTable[index].fileName, ""));
#endif
		if (!(lbl_8025C400.mStatus.mFlags & 0x100000000ULL))
			stage->mModulePath[0] = 0;
		++stage->mState;
	}
	// fall through, every step that's done moves on in the same frame
	case 1: {
		if (!stage->mDataFile.ReadEx(stage->mDataPath, 0, 0))
			break;
		stage->mDataFile.CloseHandle();
		u8* data                  = (u8*)stage->mDataFile.mBuffer;
		stage->mEnvironment.mData = data + ReadResourceOffset(data);
		stage->mPlacements._00    = (UnkStageObj*)(data + ReadResourceOffset(data + 4));
		stage->mScriptOffsets     = data + ReadResourceOffset(data + 8);
		stage->mSetupScript       = data + ReadResourceOffset(data + 0xC);
		if (stage->mSetupScript == data)
			stage->mSetupScript = NULL;
		stage->mEntryScript = data + ReadResourceOffset(data + 0x10);
		if (stage->mEntryScript == data)
			stage->mEntryScript = NULL;
		stage->mBatteryDepletedScript = data + ReadResourceOffset(data + 0x14);
		if (stage->mBatteryDepletedScript == data)
			stage->mBatteryDepletedScript = NULL;
		stage->mZButtonScript = data + ReadResourceOffset(data + 0x18);
		if (stage->mZButtonScript == data)
			stage->mZButtonScript = NULL;
		stage->mTimerExpiredScript = data + ReadResourceOffset(data + 0x1C);
		if (stage->mTimerExpiredScript == data)
			stage->mTimerExpiredScript = NULL;
		stage->_198 = data + ReadResourceOffset(data + 0x20);
		if (stage->_198 == data)
			stage->_198 = NULL;
		stage->mEventObjectPairs  = reinterpret_cast<const s32*>(data + ReadResourceOffset(data + 0x24));
		stage->mCameraAreaRecords = reinterpret_cast<CamAreaRecord*>(data + ReadResourceOffset(data + 0x28));
		if (static_cast<void*>(stage->mCameraAreaRecords) == data)
			stage->mCameraAreaRecords = NULL;
		stage->mCameraInfoRecords = reinterpret_cast<CamInfoData*>(data + ReadResourceOffset(data + 0x2C));
		if (static_cast<void*>(stage->mCameraInfoRecords) == data)
			stage->mCameraInfoRecords = NULL;
		stage->mCameraAreaExRecords = reinterpret_cast<CamAreaRecord*>(data + ReadResourceOffset(data + 0x30));
		if (static_cast<void*>(stage->mCameraAreaExRecords) == data)
			stage->mCameraAreaExRecords = NULL;
		++stage->mState;
	}
	case 2:
		if ((s8)stage->mModulePath[0] != 0) {
			if (!stage->mModule.Load(stage->mModulePath))
				break;
			++stage->mState;
		} else {
			++stage->mState;
		}
	case 3:
		++stage->mState;
	case 4:
		if (fn_8001F97C(&lbl_8025C400.mSound, index))
			++stage->mState;
		break;
	}
	return stage->mState > 4;
}

typedef s32 (*StageFunction)(s32 function, s32 count, s32* args);

static s32 CallStageFunction(s32 function, s32 count, s32* args)
{
	if (gStageResources.mModule.mModule != NULL) {
		return ((StageFunction)gStageResources.mModule.mModule->prolog)(function, count, args);
	}
	return -1;
}

/**
 * @note Address: 0x8006F338
 * @note Size: 0x58
 */
extern "C" s32 fn_8006F338(s32 function, s32 count, s32* args)
{
	if (gStageResources.mModule.IsLoaded())
		return CallStageFunction(function, count, args);
	return -1;
}

/**
 * @note Address: 0x8006F390
 * @note Size: 0x1C
 */
extern "C" s32 GetStageCollectionFlagBase(s32 index)
{
	const u32 flagBaseOffset = 0xA;
	const u8* environment    = gStageResources.mEnvironment.mData;
	const s16* flagBases     = reinterpret_cast<const s16*>(environment + flagBaseOffset);
	return flagBases[index];
}

/**
 * @note Address: 0x8006F3AC
 * @note Size: 0x10
 */
extern "C" CamAreaRecord* GetStageCameraAreaExRecords()
{
	return gStageResources.mCameraAreaExRecords;
}

/**
 * @note Address: 0x8006F3BC
 * @note Size: 0x10
 */
extern "C" CamInfoData* GetStageCameraInfoRecords()
{
	return gStageResources.mCameraInfoRecords;
}

/**
 * @note Address: 0x8006F3CC
 * @note Size: 0x10
 */
extern "C" CamAreaRecord* GetStageCameraAreaRecords()
{
	return gStageResources.mCameraAreaRecords;
}

/**
 * @note Address: 0x8006F3DC
 * @note Size: 0x10
 */
extern "C" const s32* GetStageEventObjectPairs()
{
	return gStageResources.mEventObjectPairs;
}

/**
 * @note Address: 0x8006F3EC
 * @note Size: 0x10
 */
extern "C" u8* GetStageTimerExpiredScript()
{
	return gStageResources.mTimerExpiredScript;
}

/**
 * @note Address: 0x8006F3FC
 * @note Size: 0x10
 */
extern "C" u8* GetStageZButtonScript()
{
	return gStageResources.mZButtonScript;
}

/**
 * @note Address: 0x8006F40C
 * @note Size: 0x10
 */
extern "C" u8* GetStageBatteryDepletedScript()
{
	return gStageResources.mBatteryDepletedScript;
}

/**
 * @note Address: 0x8006F41C
 * @note Size: 0x10
 */
extern "C" u8* GetStageEntryScript()
{
	return gStageResources.mEntryScript;
}

/**
 * @note Address: 0x8006F42C
 * @note Size: 0x10
 */
extern "C" u8* GetStageSetupScript()
{
	return gStageResources.mSetupScript;
}

/**
 * @note Address: 0x8006F43C
 * @note Size: 0x54
 */
extern "C" u8* GetStageScriptByIndex(s32 index)
{
	u32 offset = ReadResourceOffset(gStageResources.mScriptOffsets + index * 4);
	return offset == 0 ? NULL : static_cast<u8*>(gStageResources.mDataFile.mBuffer) + offset;
}

/**
 * @note Address: 0x8006F490
 * @note Size: 0x10
 */
extern "C" u8* GetStageDataBuffer()
{
	return static_cast<u8*>(gStageResources.mDataFile.mBuffer);
}

/**
 * @note Address: 0x8006F4A0
 * @note Size: 0x18
 */
extern "C" UnkStageObj* GetStagePlacementByIndex(s32 index)
{
	return gStageResources.mPlacements._00 + index;
}

/**
 * @note Address: 0x8006F4B8
 * @note Size: 0x10
 */
extern "C" EnvInfo* GetStageEnvironment()
{
	return &gStageResources.mEnvironment;
}

/**
 * @note Address: 0x8006F4C8
 * @note Size: 0x1C
 */
extern "C" BOOL IsStageDataLoaded()
{
	return gStageResources.mDataFile.mBuffer != NULL;
}

extern "C" {
extern u8 HSD_VIData[];
BOOL fn_8006EE24(Stage* stage, s32 index);
}

/**
 * @note Address: 0x8006F4E4
 * @note Size: 0x60
 */
extern "C" void fn_8006F4E4()
{
	GXColor color                  = *(GXColor*)gStageResources.mEnvironment.mData;
	*(GXColor*)(HSD_VIData + 0x48) = color; // current.vi.bg_color
	gStageResources.mModule.Print();
}

/**
 * @note Address: 0x8006F544
 * @note Size: 0x90
 */
extern "C" void fn_8006F544()
{
	if (gStageResources.mModule.IsLoaded()) {
		OSModuleHeader* module = gStageResources.mModule.mModule;
		if (module != NULL) {
			typedef s32 (*StageFunction)(s32 function, s32 count, s32* args);
			StageFunction entry = reinterpret_cast<StageFunction>(module->prolog);
			entry(6, 0, NULL);
		}
	}
	gStageResources.mModule.Unload();
	CFile* file = &gStageResources.mDataFile;
	file->Close();
	gStageResources.mState = 0;
}

/**
 * @note Address: 0x8006F5D4
 * @note Size: 0x2C
 */
extern "C" BOOL fn_8006F5D4(s32 index)
{
	return fn_8006EE24(&gStageResources, index);
}

enum StageTextField {
	STAGE_TEXT_NAME        = 0,
	STAGE_TEXT_DESCRIPTION = 4,
};

static const s32 STAGE_TEXT_TABLE_OFFSET = 0x38;
static const s32 FIRST_EXTENDED_STAGE    = 100;

static s32 StageCount()
{
	s32 count = 0;
	while (stageTable[count].fileName != NULL)
		++count;
	return count;
}

// Extended IDs point past the null entry separating the two groups of stages.
static s32 StageTableIndex(s32 index)
{
	return index < FIRST_EXTENDED_STAGE ? index : StageCount() + 1 - FIRST_EXTENDED_STAGE + index;
}

/**
 * @note Address: 0x8006F600
 * @note Size: 0x54
 */
extern "C" u32 CheckStageFlag(s32 index, u32 mask)
{
	s32 tableIndex         = StageTableIndex(index);
	const StageDesc* stage = stageTable + tableIndex;
	return mask & stage->flags;
}

/**
 * @note Address: 0x8006F654
 * @note Size: 0xE8
 */
extern "C" s32 FindStageIndexByName(const char* name)
{
	s32 index = 0;
	while (stageTable[index].fileName != NULL) {
		if (strcmp(name, stageTable[index].fileName) == 0)
			return index;
		++index;
	}
	++index;
	while (stageTable[index].fileName != NULL) {
		if (strcmp(name, stageTable[index].fileName) == 0)
			return index - StageCount() + FIRST_EXTENDED_STAGE - 1;
		++index;
	}
	return -1;
}

static const char* StageMessage(s32 index, s32 textField)
{
	s32 tableIndex         = StageTableIndex(index);
	const StageDesc* stage = stageTable + tableIndex;
	s32 message            = stage->message;
	if (message >= 0) {
		u8* data   = gGlobalScriptResources.mData;
		u8* record = data + ReadResourceOffset(data + STAGE_TEXT_TABLE_OFFSET) + message * 8;
		return (const char*)(data + ReadResourceOffset(record + textField));
	}
	return NULL;
}

/**
 * @note Address: 0x8006F73C
 * @note Size: 0xD0
 */
extern "C" const char* GetStageDesc(s32 index)
{
	return StageMessage(index, STAGE_TEXT_DESCRIPTION);
}

/**
 * @note Address: 0x8006F80C
 * @note Size: 0xCC
 */
extern "C" const char* GetStageName(s32 index)
{
	return StageMessage(index, STAGE_TEXT_NAME);
}

/**
 * @note Address: 0x8006F8D8
 * @note Size: 0x4C
 */
extern "C" const char* GetStageFileName(s32 index)
{
	const s32 tableIndex = StageTableIndex(index);
	return stageTable[tableIndex].fileName;
}

/**
 * @note Address: 0x8006F924
 * @note Size: 0x28
 */
extern "C" s32 GetStageNum()
{
	return StageCount();
}

Stage gStageResources;
Globals gGlobalScriptResources;

/**
 * @note Address: 0x8006F94C
 * @note Size: 0x128
 */
// __sinit_stage_cpp, builds gStageResources and gGlobalScriptResources
