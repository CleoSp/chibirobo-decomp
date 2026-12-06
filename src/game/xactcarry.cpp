#include "game/xchr.h"

extern "C" Vec GetLiftTargetContactOffset(XActLift* action, XObj* target);

/**
 * @note Address: 0x800CE904
 * @note Size: 0xA4
 */
extern "C" void UpdateCarriedObjectPosition(XActLift* action, XObj* target)
{
	target->SetPos(GetPlayerCarryJointWorldPosition(action->mOwner) - GetLiftTargetContactOffset(action, target), 0);
}
