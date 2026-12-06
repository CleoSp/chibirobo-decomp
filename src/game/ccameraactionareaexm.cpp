#include "game/ccameraaction.h"

// These actions share the same area and zoom state.

/**
 * @note Address: 0x80015C54
 * @note Size: 0x10
 */
f32 CCameraActionAreaExM::GetZoomFactor()
{
	return gCameraAreaState._10;
}

/**
 * @note Address: 0x80015C64
 * @note Size: 0x10
 */
s32 CCameraActionAreaExM::GetZoomLevel()
{
	return gCameraAreaState._14;
}

/**
 * @note Address: 0x80015C74
 * @note Size: 0x10
 */
void CCameraActionAreaExM::SetZoomLevel(s32 mode)
{
	gCameraAreaState._14 = mode;
}

/**
 * @note Address: 0x80015C84
 * @note Size: 0x44
 */
s32 CCameraActionAreaExM::FindAreaAt(const Vec& pos)
{
	return fn_801374F4(&gCameraAreaState, pos);
}
