#include "game/hsd_jobj.h"
#include "game/stagedata.h"
#include "game/menu.h"

/**
 * @note Address: 0x80031584
 * @note Size: 0xC8
 */
extern "C" BOOL LoadMenuGroupResources(MenuEx* menus)
{
	if (menus->mCursor.vf9C(CoordInfo(GetSpawnData(12)))) {
		for (s32 i = 0; i < (s32)ARRAY_SIZE(menus->mMenus); ++i) {
#if !defined(VERSION_JP)
			if (menus->mMenus[i] == NULL)
				continue;
#endif
			menus->mMenus[i]->LoadTexture();
			menus->mMenus[i]->mCursor = &menus->mCursor;
		}
		return TRUE;
	}
	return FALSE;
}
