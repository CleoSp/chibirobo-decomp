#include "game/xact.h"

/**
 * @note Address: 0x800B26A0
 */
extern "C" BOOL IsPlayerActionMoveDirection(const XAction* action, s32 wanted)
{
	return action->mMoveDirection == wanted;
}
