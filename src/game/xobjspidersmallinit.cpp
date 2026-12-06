#include "game/xobjspidersmall.h"
#include "PowerPC_EABI_Support/Runtime/MWCPlusLib.h"
#include "PowerPC_EABI_Support/Runtime/global_destructor_chain.h"

// The game's static initializer copies the member function table in state order.
struct XObjSpiderSmallData {
	u8 _000[0x130];                  // _000
	SmallSpiderStateTable mDefaults; // _130
	SmallSpiderStateTable mStates;   // _1A8, lbl_8022B230
};

extern "C" {
extern XObjSpiderSmallData lbl_8022B088;
}

/**
 * @note Address: 0x800FFFA0
 * @note Size: 0x17C
 */
// todo: the tu's __sinit, the statics it sets up are other units'
extern "C" void fn_800FFFA0()
{
	__construct_array(lbl_8037E97C, (ConstructorDestructor)fn_80100204, (ConstructorDestructor)fn_80100154, sizeof(lbl_8037E97C[0]), 39);
	__register_global_object(NULL, (void*)fn_8010011C, lbl_8037E970);
	lbl_8022B088.mStates = lbl_8022B088.mDefaults;
}

__declspec(section ".ctors") extern void (*const spiderSmallInit)() = fn_800FFFA0;
