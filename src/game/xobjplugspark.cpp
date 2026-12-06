#include "game/xobjattachment.h"
#include "game/cvec.h"

namespace {
inline void AimAlongSegment(XObjPlugCordNode* spark, const XObjPlugCordPoint* points, s32 direction)
{
	spark->mDir = points[spark->mIndex + direction].mPos - points[spark->mIndex].mPos;
	spark->mDir.Normalize();
}
} // namespace

/**
 * @note Address: 0x800DBDDC
 * @note Size: 0x660 (US)
 */
extern "C" void fn_800DBDDC(XObjPlugCordNode* spark, XObjPlugCordPoint* points, s32 count, f32)
{
	if (!spark->mState || (spark->mMode != 1 && spark->mMode != -1))
		return;

	const s32 direction           = -spark->mMode;
	CInterfaceInterpolation& step = spark->mStep;
	AimAlongSegment(spark, points, direction);
	spark->mPos = points[spark->mIndex].mPos + spark->mDir * spark->mDistance;

	const f32 remaining = PSVECDistance(&spark->mPos, &points[spark->mIndex + direction].mPos);
	if (!(remaining > step.Get())) {
		const s32 next = spark->mIndex + direction;
		if (next == (direction < 0 ? 0 : count - 2))
			spark->mState = 0;
		spark->mIndex = next;
		if (next == 0) {
			// A retired spark's position and direction are discarded before it is reused.
			// The retail calculation of that position reads past the start of the cord.
			spark->mDistance = step.Get() - remaining;
			step.Step(1.0f);
			return;
		}
		AimAlongSegment(spark, points, direction);
		spark->mPos      = points[spark->mIndex].mPos + spark->mDir * (step.Get() - remaining);
		spark->mDistance = step.Get() - remaining;
		step.Step(1.0f);
	} else {
		spark->mPos += spark->mDir * step.Get();
		spark->mDistance += step.Get();
	}

#if !defined(VERSION_JP)
	if (direction < 0) {
		// US and PAL also expire a spark whose offset has passed the last backward segment.
		const f32 distance = PSVECDistance(&spark->mPos, &points[spark->mIndex - 1].mPos);
		const f32 segment  = PSVECDistance(&points[spark->mIndex].mPos, &points[spark->mIndex - 1].mPos);
		if (distance > segment && spark->mIndex == 1)
			spark->mState = 0;
	}
#endif
}
