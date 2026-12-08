#include "game/wii/cgame.h"
#include "rel/wii/module.h"
#include "game/wii/relmodule.h"

typedef void (*RelCtorFunc)(void);

extern "C" {
extern RelCtorFunc _ctors[];
extern RelCtorFunc _dtors[];

void _unresolved(void);
void _epilog(void);
}

static inline void RunFuncs(RelCtorFunc* funcs)
{
	while (*funcs != NULL) {
		(*funcs)();
		funcs++;
	}
}

s32 _prolog(s32 cmd, s32 count, s32* args)
{
	s32 ret = 0;
	if (cmd < 0) {
		RunFuncs(_ctors);
	} else {
		// Wii links the stage handlers into the DOL.
		if (cmd < 7) {
			StageHook* hooks = gStageHooks[gGame.mStage];
			if (hooks != NULL) {
				if (hooks[cmd] != NULL) {
					ret = hooks[cmd](count);
				} else {
					ret = 1;
				}
			} else {
				ret = 1;
			}
		} else if (cmd >= 7) {
			StageCommand* commands = gStageCommands[gGame.mStage];
			if (commands != NULL && commands[cmd - 7] != NULL) {
				ret = commands[cmd - 7](cmd, count, args);
			}
		}
	}
	return ret;
}

void _epilog(void)
{
	RunFuncs(_dtors);
}

void _unresolved(void)
{
	u32 i;
	u32* p;

	OSReport("\nError: A called an unlinked function.\n");
	OSReport("Address:      Back Chain    LR Save\n");
	for (i = 0, p = (u32*)OSGetStackPointer(); p != NULL && (u32)p != 0xFFFFFFFF && i++ < 16; p = (u32*)*p) {
		OSReport("0x%08x:   0x%08x    0x%08x\n", p, p[0], p[1]);
	}
	OSReport("\n");
}
