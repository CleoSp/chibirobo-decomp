extern "C" {
#include <sysdolphin/controller.h>
}
#include "game/cpad.h"

extern CPadEx* sPadEx;

/**
 * @note Address: 0x8019E3C8
 * @note Size: 0x28
 */
CPad::CPad(u8 port)
{
	mPad = &sPadEx->mPad[port];
}
