#include "types.h"
#include "Dolphin/PPCArch.h"
#include "Dolphin/OS.h"

// The special-purpose-register accessors are assembly functions in the SDK; as in upstream's
// GameCube SDK reconstruction they live in the neighboring .s units. PPCMthid4 is C with two
// mtspr lines in the SDK, as in
// ogws: https://github.com/doldecomp/ogws/blob/master/src/revolution/BASE/PPCArch.c
// xenoblade: https://github.com/xbret/xenoblade/blob/main/libs/RVL_SDK/src/revolution/base/PPCArch.c

#define HID0_SPD 0x00000200 // Speculative cache access disable
#define HID4_H4A 0x80000000

/**
 * @note Address: 0x8017F530
 * @note Size: 0x28
 */
void PPCDisableSpeculation(void)
{
	PPCMthid0(PPCMfhid0() | HID0_SPD);
}

void PPCMthid4(register u32 val)
{
	if (val & HID4_H4A) {
		asm { mtspr 0x3F3, val }
	} else {
		OSReport("H4A should not be cleared because of Broadway errata.\n");
		val |= HID4_H4A;

		asm { mtspr 0x3F3, val }
	}
}
