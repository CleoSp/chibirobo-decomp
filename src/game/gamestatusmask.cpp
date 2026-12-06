#include "game/cgame.h"

/**
 * @note Address: 0x800B2FC4
 */
extern "C" u64 GetMaskedGameStatus(const CGame* game, u64 mask)
{
	return game->mStatus.mFlags & mask;
}
