#include "game/xobjspidersmall.h"

/**
 * @note Address: 0x800F5678
 * @note Size: 0xC
 */
extern "C" u8 HasSmallSpiderEmerged(XObjSpiderSmall* spider)
{
	const u32 emerged = 0x40;
	return (spider->mSpiderStatus.mFlags & emerged) != 0;
}

/**
 * @note Address: 0x800F5684
 * @note Size: 0xC
 */
extern "C" u8 IsSmallSpiderGrabbingPlayer(XObjSpiderSmall* spider)
{
	const u32 grabbingPlayer = 0x00800000;
	return (spider->mSpiderStatus.mFlags & grabbingPlayer) != 0;
}
