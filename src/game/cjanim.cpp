#include "game/cobj.h"

/**
 * @note Address: 0x8008A360
 * @note Size: 0x2C
 */
void CJAnim::Release()
{
	if (mArchive != NULL) {
		CJArchive::Release();
	}
}
