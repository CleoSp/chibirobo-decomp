#include "game/cgame.h"
#include "game/menu.h"
#include "game/xchr.h"

#if defined(VERSION_JP)
/**
 * @note Address: JP 0x80046AD0
 * @note Size: 0x8
 */
extern "C" u32 GetPCDialogueNumber(MenuPC* menu)
{
	return menu->mDialogueNumber;
}
#endif

/**
 * @note Address: 0x80048EB0
 * @note Size: 0x8
 */
extern "C" s32 GetPlayerLevel(Params* params)
{
	return params->mLevel;
}

/**
 * @note Address: 0x80048EB8
 * @note Size: 0x20
 */
extern "C" Params* GetPlayerParamsByIndex(CGame* game, s32 index)
{
	u8* players     = reinterpret_cast<u8*>(game->mPlayer);
	XObjChr* player = reinterpret_cast<XObjChr*>(players + index * game->mPlayerStride);
	return &player->mParams;
}
