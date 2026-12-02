#ifndef _GAME_WII_STAGEDATA_H
#define _GAME_WII_STAGEDATA_H

#include "types.h"

// what stage.cpp hands out of the loaded stage file. apart from stage.h, which drags in
// the sdk os headers through CModule

// the stage file's environment block, class name from RTTI
class EnvInfo {
public:
	u8* mData; // _00
	// _04 vtable

	EnvInfo(u8* data)
	    : mData(data)
	{
	}
	virtual ~EnvInfo() { } // _08
};
STATIC_ASSERT(sizeof(EnvInfo) == 8);

struct StagePlacement;
struct CamInfoData;
struct CamAreaRecord;

struct StageEventObject {
	s32 objectIndex; // A negative index ends the list.
	s32 eventId;
};
STATIC_ASSERT(sizeof(StageEventObject) == 8);

extern "C" {
StagePlacement* GetSpawnData(s32 index);
StagePlacement* GetStageObjectPlacementByIndex(s32 index);
s32 CallStageModule(s32 function, s32 count, s32* args);
s32 GetStageCollectionFlagBase(s32 index);
const StageEventObject* GetStageEventObjectPairs(void);
CamAreaRecord* GetStageCameraAreaExRecords(void);
CamInfoData* GetStageCameraInfoRecords(void);
CamAreaRecord* GetStageCameraAreaRecords(void);
u8* GetStageSetupScript(void);
u8* GetStageEntryScript(void);
u8* GetStageBatteryDepletedScript(void);
u8* GetStageZButtonScript(void);
u8* GetStageTimerExpiredScript(void);
u8* GetStageScriptByIndex(s32 index);
u8* GetStageDataBuffer(void);
EnvInfo* GetStageEnvironment(void);
s32 FindStageIndexByName(const char* name);
const char* GetStageFileName(s32 index);
const char* GetStageName(s32 index);
const char* GetStageDesc(s32 index);
u32 CheckStageFlag(s32 index, u32 mask);
s32 GetDefaultStageIndex();
s32 GetStageNum();
BOOL IsStageDataLoaded(void);
void ApplyStageClearColor();
BOOL LoadStageByIndex(s32 index);
void UnloadStageDataAndModule();
// returns 0
s32 fn_800929EC();
void fn_80092EC8(void);
}

inline const u8* GetEnvData()
{
	return GetStageEnvironment()->mData;
}

// the current stage's settings, at the start of the environment block; the GameCube keeps
// the struct in game/cgameutil.h
struct UnkStageInfo {
	u8 _00[0x6];        // _00
	s16 mCameraMode;    // _06
	u8 mMirrorFade;     // _08
	u8 _09[0x10 - 0x9]; // _09
	u8 mFlags;          // _10, bit 0 keeps the shadows at full strength
};
STATIC_ASSERT(sizeof(UnkStageInfo) == 0x12);

static inline const UnkStageInfo* GetStageInfo()
{
	return reinterpret_cast<const UnkStageInfo*>(GetEnvData());
}

#endif
