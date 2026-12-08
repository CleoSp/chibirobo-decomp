#ifndef _GAME_WII_STAGETABLE_H
#define _GAME_WII_STAGETABLE_H

#include "types.h"

struct StageDesc {
	const char* fileName;
	const char* moduleName;
	const char* soundBank;
	s32 firstSoundId;
	s32 message;
	u32 flags;
};
extern "C" StageDesc stageTable[];

STATIC_ASSERT(sizeof(StageDesc) == 0x18);
extern "C" s32 GetStageFirstSoundId(s32 index);
extern "C" const char* GetStageNameOrFileName(s32 index);

#endif
