#ifndef _REL_WII_MODULE_H
#define _REL_WII_MODULE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The Wii links the stage code into the main program: every stage has a table of its seven hooks
// and a table of its script commands.
typedef s32 (*StageHook)(s32 arg);
typedef s32 (*StageCommand)(s32 cmd, s32 count, s32* args);

extern StageHook* gStageHooks[40];
extern StageCommand* gStageCommands[40];

#ifdef __cplusplus
}
#endif

#endif
