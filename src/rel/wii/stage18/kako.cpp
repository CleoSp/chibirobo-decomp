#include "game/wii/cgame.h"

extern "C" s32 Stage18_Update(s32 arg)
{
	Vec pos;
	pos.x = -278.67f;
	pos.y = 0.0f;
	pos.z = 265.43f;
	if (IsWiiSfxPlaying(&gGame.mSound, 0x453)) {
		SetWiiSfxVolume(&gGame.mSound, 0x453, GetSoundVolumeAtPosition(&gGame.mSound, &pos, 0), 0.0f);
	}
	return 1;
}
