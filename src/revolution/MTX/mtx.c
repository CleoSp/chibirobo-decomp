#include "revolution/mtx.h"
#include "math.h"

/**
 * @note Address: 0x8018EAAC
 * @note Size: 0x7C
 */
void PSMTXRotRad(Mtx m, char axis, f32 rad)
{
	f32 sinA, cosA;
	sinA = sin(rad);
	cosA = cos(rad);
	PSMTXRotTrig(m, axis, sinA, cosA);
}
