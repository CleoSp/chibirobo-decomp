#include "game/menu.h"

extern "C" void fn_80026B9C(Cursor* cursor, u32 frames);

/**
 * @note Address: 0x80062390
 * @note Size: 0x48
 */
void MenuCursor::vfA4(u32 frames)
{
	if (mStatus.mFlags & 1ULL)
		fn_80026B9C(this, frames);
}

/**
 * @note Address: 0x800623D8
 * @note Size: 0x20
 */
void MenuCursor::vf98()
{
	fn_800928E8(this);
}
