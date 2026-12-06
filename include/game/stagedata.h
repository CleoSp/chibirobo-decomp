#ifndef _GAME_STAGEDATA_H
#define _GAME_STAGEDATA_H

#include "types.h"

// what stage.cpp hands out of the loaded stage file. apart from stage.h, which drags in
// the sdk os headers through CModule

class EnvInfo;
struct UnkStageObj;
struct CamInfoData;
struct CamAreaRecord;

enum StageCollection {
	STAGE_COLLECTION_ITEMS,
	STAGE_COLLECTION_COINS,
	STAGE_COLLECTION_DUST,
};

extern "C" {
UnkStageObj* GetSpawnData(s32 index);
UnkStageObj* fn_8006EDB4(s32 index);
s32 fn_8006F338(s32 function, s32 count, s32* args);
s32 GetStageCollectionFlagBase(s32 index);
CamAreaRecord* GetStageCameraAreaExRecords(void);
CamInfoData* GetStageCameraInfoRecords(void);
CamAreaRecord* GetStageCameraAreaRecords(void);
const s32* GetStageEventObjectPairs();
u8* GetStageTimerExpiredScript();
u8* GetStageZButtonScript();
u8* GetStageBatteryDepletedScript();
u8* GetStageEntryScript();
u8* GetStageSetupScript();
u8* GetStageScriptByIndex(s32 index);
u8* GetStageDataBuffer();
BOOL IsStageDataLoaded();
EnvInfo* GetStageEnvironment(void);
s32 FindStageIndexByName(const char* name);
}

#endif
