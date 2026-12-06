#include "game/xobjarmy.h"

extern "C" {
extern XObjFloor* lbl_8022A530[3];
void fn_800E6B70(XObjArmyShot* shot, u32 frames);
}

namespace {
enum ArmyFloors {
	STANDARD_FLOOR,
	FALLEN_FLOOR,
	ACTION_FLOOR,
};

inline void RefreshFloor(XObjArmy* army, ArmyFloors floor)
{
	army->mFloors = lbl_8022A530[floor];
	army->_250[1] = 0;
	army->_250[0] = 0;
	fn_8008D220(army);
	fn_8008C8A4(army);
}
} // namespace

/**
 * @note Address: 0x800E9B7C
 * @note Size: 0x600
 */
extern "C" void fn_800E9B7C(XObjArmy* army, u32 frames)
{
	fn_80090ED4(army, frames);
	if (army->mFunc != NULL) {
		(army->*army->mFunc)();
	}

	switch (army->mAnimId) {
	case 4:
	case 5:
	case 6:
		if (!(army->mFlags.mFlags & XObjArmy::SPECIAL_FLOOR)) {
			const f32 switchFrame = army->mAnimId == 4 ? 20.0f : 15.0f;
			if (switchFrame <= army->CurrentFrame()) {
				RefreshFloor(army, ACTION_FLOOR);
				army->mFlags.mFlags |= XObjArmy::SPECIAL_FLOOR;
			}
		}
		if (50.0f < army->CurrentFrame()) {
			army->SetMoveDir(army->mMoveTranslate, 1.0f);
		}
		break;
	case 10:
		if (!(army->mFlags.mFlags & XObjArmy::SPECIAL_FLOOR)) {
			const f32 end = army->EndFrame();
			if (end <= army->CurrentFrame()) {
				RefreshFloor(army, FALLEN_FLOOR);
				army->mFlags.mFlags |= XObjArmy::SPECIAL_FLOOR;
			}
		}
		break;
	case 17:
	case 18:
		if (!(army->mFlags.mFlags & XObjArmy::SPECIAL_FLOOR)) {
			RefreshFloor(army, FALLEN_FLOOR);
			army->mFlags.mFlags |= XObjArmy::SPECIAL_FLOOR;
		}
		break;
	default:
		if (army->mFlags.mFlags & XObjArmy::SPECIAL_FLOOR) {
			RefreshFloor(army, STANDARD_FLOOR);
			army->mFlags.mFlags &= ~XObjArmy::SPECIAL_FLOOR;
		}
		break;
	}

	army->UpdateAnimSound();
	for (u32 i = 0; i < ARRAY_SIZE(army->mShots); ++i) {
		fn_800E6B70(&army->mShots[i], frames);
	}
}
