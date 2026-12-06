#include "game/cgame.h"
#include "game/xchr.h"

static inline bool OverlapsToolProbe(XObj* object, const Vec& position, f32 radius, f32 height, Vec* push, Vec* contact)
{
	const CVec from(position);
	const CVec to(position);
	return (object->vfFC(&from, &to, radius, height, push, contact, NULL, 0) & 3) == 3;
}

/**
 * @note Address: 0x800CE354
 * @note Size: 0x5B0
 */
extern "C" BOOL fn_800CE354(const XActLift* action, const Vec* position, f32 radius, f32 height, BOOL useTool, BOOL contactEvent,
                            BOOL checkOtherObjects, Vec* contactPoint)
{
	const s32 tool = action->mTarget->GetObjFlags();
	CGame& game    = lbl_8025C400;
	BOOL hit       = FALSE;
	for (s32 i = 0; i < game.mObjectCount; ++i) {
		XObj* object = game.GetObject(i);
		if ((object->mStatus.mFlags & 0x10001ULL) != 0x10001ULL)
			continue;

		const f32 dx       = object->mMoveTranslate.x - position->x;
		const f32 dz       = object->mMoveTranslate.z - position->z;
		const f32 distance = sqrtf(dx * dx + dz * dz);
		if (distance > 100.0f + (radius + object->_6F8))
			continue;

		CVec push;
		CVec contact;
		if (useTool && (object->mStatus.mFlags & 0x0000040000000000ULL)
		    && OverlapsToolProbe(object, *position, radius, height, &push, &contact) && object->vf140(position, tool)) {
			hit = TRUE;
			if (contactPoint != NULL)
				*contactPoint = contact;
		}

		if (!(contactEvent && (object->mStatus.mFlags & 0x0000080000000000ULL))) {
			if (!checkOtherObjects || (object->mStatus.mFlags & 0x0002000000100000ULL) || object == action->mTarget
			    || object == action->mOwner)
				continue;
		}
		if (OverlapsToolProbe(object, *position, radius, height, &push, &contact)) {
			const XObjChr* player = action->mOwner;
			object->vf13C(&contact, player->_158A8, player->mItemTintWord);
			hit = TRUE;
			if (contactPoint != NULL)
				*contactPoint = contact;
		}
	}
	return hit;
}
