#include "types.h"
#include <string.h>
#include "game/stagedata.h"
#include "game/startup.h"

class CGame;

extern "C" char* strtok(char* string, const char* delimiters);

/**
 * @note Address: 0x80013580
 * @note Size: 0xCC
 */
// CGame's Initialize, reads the /stage: and /slot: options
extern "C" void fn_80013580(CGame* game, s32 argc, char** argv)
{
	for (s32 i = 1; i < argc; ++i) {
		switch (argv[i][0]) {
		case '/':
			break;
		default:
			continue;
		}
		char* option = strtok(argv[i] + 1, ":");
		if (strcmp(option, "stage") == 0) {
			lbl_8020FBC0.mStage = FindStageIndexByName(strtok(NULL, " "));
		} else if (strcmp(option, "slot") == 0) {
			lbl_8020FBC0.mSlot = (s8)strtok(NULL, " ")[0] - 'A';
		}
	}
}
