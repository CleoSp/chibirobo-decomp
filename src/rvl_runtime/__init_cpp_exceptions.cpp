#include "PowerPC_EABI_Support/Runtime/NMWException.h"
#include "PowerPC_EABI_Support/Runtime/__ppc_eabi_linker.h"

static int fragmentID = -2;

// The Wii runtime reads r2 in place (retail __init_cpp_exceptions has `mr r4, r2`), as in
// https://github.com/doldecomp/ogws/blob/master/src/runtime/__init_cpp_exceptions.cpp
static char* GetR2() {
	register char* toc;

	asm { mr toc, r2 }

	return toc;
}

extern "C" {
/**
 * @note Address: 0x80232810
 * @note Size: 0x3C
 */
void __init_cpp_exceptions()
{
	if (fragmentID == -2) {
		char* R2   = GetR2();
		fragmentID = __register_fragment(_eti_init_info, R2);
	}
}

/**
 * @note Address: 0x8023284C
 * @note Size: 0x34
 */
void __fini_cpp_exceptions()
{
	if (fragmentID != -2) {
		__unregister_fragment(fragmentID);
		fragmentID = -2;
	}
}
}

DECL_SECT(".ctors") extern void* const __init_cpp_exceptions_reference  = __init_cpp_exceptions;
DECL_SECT(".dtors") extern void* const __destroy_global_chain_reference = __destroy_global_chain;
DECL_SECT(".dtors") extern void* const __fini_cpp_exceptions_reference  = __fini_cpp_exceptions;
