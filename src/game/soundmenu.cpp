#include "game/csound.h"

extern "C" {
extern s32 gSoundMenuEffects[10];
extern s32 gSoundMenuSelections[5];
}

/**
 * @note Address: JP 0x8001DB48
 * @note Size: 0x80
 */
void SetSoundMenuSelection(CSound* sound, s32 index, s32 selection)
{
	if (index < 0 || index >= ARRAY_SIZE(gSoundMenuSelections)) {
		return;
	}
	if (selection < 0 || selection >= ARRAY_SIZE(gSoundMenuEffects)) {
		return;
	}
	fn_8001E904(sound, gSoundMenuEffects[selection], 0xFF);
	gSoundMenuSelections[index] = selection;
}

/**
 * @note Address: JP 0x8001DBC8
 * @note Size: 0x2C
 */
s32 GetSoundMenuSelection(CSound*, s32 index)
{
	if (index < 0 || index >= ARRAY_SIZE(gSoundMenuSelections)) {
		return -1;
	}
	return gSoundMenuSelections[index];
}
