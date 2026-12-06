#include "game/ccameraaction.h"

/**
 * @note Address: 0x8001160C
 * @note Size: 0x28
 */
void CCameraActionAreaExM::ResetAreaState()
{
	fn_80137EB8(&gCameraAreaState);
}

/**
 * @note Address: 0x80011634
 * @note Size: 0x4
 */
// todo: weak copy
extern "C" void vf14__22CInterfaceCameraActionFv(CInterfaceCameraAction* action)
{
}
