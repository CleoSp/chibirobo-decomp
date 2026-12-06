#include "game/xact.h"
#include <math.h>

/**
 * @note Address: 0x800A2BD0
 * @note Size: 0x64
 */
extern "C" s32 ClassifyFloat(f32 value)
{
	const s32 exponentMask = 0x7F800000;
	const s32 fractionMask = 0x007FFFFF;
	union {
		f32 value;
		s32 bits;
	} encoding;
	encoding.value = value;
	s32 bits       = encoding.bits;
	switch (bits & exponentMask) {
	case exponentMask:
		return (bits & fractionMask) ? FP_NAN : FP_INFINITE;
	case 0:
		return (bits & fractionMask) ? FP_SUBNORMAL : FP_ZERO;
	}
	return FP_NORMAL;
}

/**
 * @note Address: 0x800A2C34
 * @note Size: 0x14
 */
extern "C" BOOL IsCopterActionState(const XAction* action, s32 state)
{
	return state == action->mState;
}

// todo: weak copy
/**
 * @note Address: 0x800A2C48
 * @note Size: 0x28
 */
extern "C" CVec fn_800A2C48(const Vec& value)
{
	return CVec(value);
}
