#include "game/xobjactor.h"

bool XObjActorPapa::IsFree()
{
	const u64 active = 1;
	const u32 busy   = 0x2000;
	if ((mStatus.mFlags & active) == 0) {
		return true;
	}
	return !(mActorStatus.mFlags & busy);
}
