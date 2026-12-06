#include "game/xobjflags.h"
#include "PowerPC_EABI_Support/Runtime/MWCPlusLib.h"

extern "C" {
extern XObjItem lbl_80441120[0x40];
XObjItem* __dt__8XObjItemFv(XObjItem* object, s32 flags);
}

/**
 * @note Address: 0x80134380
 * @note Size: 0x38
 */
// todo: weak copy
extern "C" void fn_80134380()
{
	__destroy_arr(lbl_80441120, (ConstructorDestructor*)__dt__8XObjItemFv, sizeof(XObjItem), ARRAY_SIZE(lbl_80441120));
}

/**
 * @note Address: 0x801343B8
 * @note Size: 0x48
 */
XObjItem::XObjItem()
{
	mFlags = &lbl_8037DDBC;
}
