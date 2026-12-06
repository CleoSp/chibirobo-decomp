#include "game/cgame.h"

// where the top counter sits
/**
 * @note Address: 0x80068C24
 * @note Size: 0x68
 */
extern "C" void fn_80068C24(void*, f32* x, f32* y)
{
	f32 height = lbl_8025C400._417C * 0.5f + lbl_8025C400._4174;
	f32 limit  = height >= 418.0f ? 418.0f : height;
	f32 top    = limit - 64.0f - 40.0f - 9.0f;
	if (x != NULL)
		*x = 60.0f;
	if (y != NULL)
		*y = top;
}

// steps value toward target, frozen while the game is paused
/**
 * @note Address: 0x80068C8C
 * @note Size: 0x84
 */
extern "C" void fn_80068C8C(f32* value, f32* target, f32 step)
{
	if (lbl_8025C400.mStatus.mFlags & 0x0000200000000000ULL)
		return;
	if (*value > *target) {
		f32 next = *value - step;
		*value   = next;
		if (next < *target)
			*value = *target;
	}
	if (*value < *target) {
		f32 next = *value + step;
		*value   = next;
		if (next > *target)
			*value = *target;
	}
}
