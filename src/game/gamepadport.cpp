#include "game/cgame.h"

/**
 * @note Address: 0x800B2F00
 * @note Size: 0xC
 */
extern "C" u32 GetHeldPadButtons(const CPadOne* pad, u32 mask)
{
	return pad->mButton & mask;
}

/**
 * @note Address: 0x800B2F0C
 */
extern "C" CPadOne* GetPadForPort(CGame* game, u8 port)
{
	CPadOne* pads = game->mPadOne;
	return &pads[port];
}
