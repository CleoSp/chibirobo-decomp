#ifndef NW4R_MATH_ARITHMETIC_H
#define NW4R_MATH_ARITHMETIC_H
#include <nw4r/types_nw4r.h>

#include <nw4r/db/db_assert.h>
#include <nw4r/math/math_constant.h>

#include "revolution/os/OSFastCast.h"
#include "revolution/os/OSAlarm.h"
#include "Dolphin/os.h"

#include <cmath>

namespace nw4r {
namespace math {

/******************************************************************************
 *
 * Implementation details
 *
 ******************************************************************************/
namespace detail {

f32 FExp(f32 x);
f32 FLog(f32 x);

} // namespace detail

/******************************************************************************
 *
 * Arithmetic functions
 *
 ******************************************************************************/
f32 FrSqrt(f32 x);

// FAbs, FInv and FSelect are inline asm (fabs; fres with paired-single refinement; fsel) in the
// reference decomps (ogws, xenoblade); here they use the compiler's __fabsf, __fres and __fsel.
inline f32 FAbs(f32 x) {
    return __fabsf(x);
}

inline f32 FCeil(f32 x) {
    return std::ceilf(x);
}

inline f32 FExp(f32 x) {
    return detail::FExp(x);
}

inline f32 FFloor(f32 x) {
    return std::floorf(x);
}

inline f32 FInv(f32 x) {
    f32 r = static_cast<f32>(__fres(x));
    return (r + r) - x * (r * r);
}

inline f32 FMod(f32 x, f32 y) {
    return std::fmodf(x, y);
}

inline f32 FModf(f32 x, f32* pY) {
    return std::modff(x, pY);
}

inline f32 FSqrt(f32 x) {
    // the warning is there only with NW4R_ASSERT: the final library has none (retail g3d_calcview,
    // 0x80271518), the game's units keep it. The library's own name for this header is arithmetic.h
    NW4R_DB_ASSERT_WARN_FILELINE("arithmetic.h", 627, x >= 0.0f, "FSqrt: Input is out of the domain.");

    return x <= 0.0f ? 0.0f : x * FrSqrt(x);
}

inline f32 FLog(f32 x) {
    if (x > 0.0f) {
        return detail::FLog(x);
    }

    return NW4R_MATH_QNAN;
}

inline f32 FSelect(f32 value, f32 ge_zero, f32 lt_zero) {
    return static_cast<f32>(__fsel(value, ge_zero, lt_zero));
}

/******************************************************************************
 *
 * Fastcast functions
 *
 ******************************************************************************/
inline f32 U16ToF32(u16 arg) {
    f32 ret;
    OSu16tof32(&arg, &ret);
    return ret;
}
inline u16 F32ToU16(f32 arg) {
    u16 ret;
    OSf32tou16(&arg, &ret);
    return ret;
}

inline f32 S16ToF32(s16 arg) {
    f32 ret;
    OSs16tof32(&arg, &ret);
    return ret;
}
inline s16 F32ToS16(f32 arg) {
    s16 ret;
    OSf32tos16(&arg, &ret);
    return ret;
}

inline u32 F32AsU32(f32 arg) {
    return *reinterpret_cast<u32*>(&arg);
}
inline f32 U32AsF32(u32 arg) {
    return *reinterpret_cast<f32*>(&arg);
}

inline s32 FGetExpPart(f32 x) {
    s32 s = F32AsU32(x);
    return ((s >> 23) & 0xFF) - 127;
}
inline f32 FGetMantPart(f32 x) {
    u32 u = F32AsU32(x);
    return U32AsF32((u & 0x807FFFFF) | 0x3F800000);
}

} // namespace math
} // namespace nw4r

#endif
