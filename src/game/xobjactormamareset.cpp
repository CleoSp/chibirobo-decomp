#include "game/xobjactor.h"
#include "game/xchr.h"
#include "game/cgame.h"

extern "C" {
extern XObjActorMama::StateFunc lbl_8022D5E8;
}

/**
 * @note Address: 0x8012926C
 * @note Size: 0xB0
 */
extern "C" void fn_8012926C(XObjActorMama* object)
{
	XObjChr* player = lbl_8025C400.mPlayer;
	if (player->_980.mFlags & 0x40000000) {
		player->_980.mFlags = 0;
		player->_980.mFlags |= 0x20000000;
		player->_980.mFlags |= 7;
		player->mPadReset = TRUE;
	}
	object->mActorStatus.mFlags = 0;
	object->_C8C.mFlags         = 0;
	object->_980                = 0.0f;
	object->_984                = 0.0f;
	object->_988                = 0.0f;
	object->_C84                = object->_988;
	object->_C88                = 0;
	object->mState              = lbl_8022D5E8;
	fn_8010706C(object);
}

/**
 * @note Address: 0x8012931C
 * @note Size: 0x24
 */
extern "C" void fn_8012931C(XObjActorMama* object)
{
	object->mState = NULL;
}

/**
 * @note Address: 0x80129340
 * @note Size: 0x58
 */
extern "C" void fn_80129340(XObjActorMama* object, u32 frames)
{
	if (object->mState != NULL)
		(object->*object->mState)(frames);
}
