#include "game/wii/cgame.h"

extern "C" void SetFafaPartVisibility(s32 mode)
{
	for (s32 i = 0; i < 15; i++) {
		XObj* item = gGame.mXObjs.mPools[10].Get(i);
		if (item->GetKind() == 0x117) {
			return;
		}
	}
}
