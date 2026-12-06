extern "C" {
#include <sysdolphin/initialize.h>
}

/**
 * @note Address: 0x8001D8A0
 * @note Size: 0x20
 */
extern "C" void fn_8001D8A0(s32 framebuffer)
{
	HSD_VIDrawDoneXFB(framebuffer);
}
