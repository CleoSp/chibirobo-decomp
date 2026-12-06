#include "game/xobjarmy.h"
#include "game/cgame.h"

extern "C" {
#include <sysdolphin/random.h>

extern Vec lbl_8037E458;
extern Vec lbl_8037E464;
extern s32 lbl_8065B2A8;
}

namespace {
enum ArmyCommand {
	ARMY_SET_BOUNDS   = 0,
	ARMY_QUERY        = 1,
	ARMY_CONTROL      = 2,
	ARMY_SHOOT_AT     = 3,
	ARMY_SOUND_VOLUME = 101,
};

enum ArmyControl {
	ARMY_DEPLOY         = 0,
	ARMY_END_ACTION     = 1,
	ARMY_STOP           = 2,
	ARMY_SET_HIT_TARGET = 3,
	ARMY_QUIET_SHOTS    = 4,
	ARMY_CLEAR_SHOT_HIT = 5,
	ARMY_SKIP_ANIM_7    = 6,
};

const f32 SCRIPT_UNITS_PER_WORLD_UNIT = 100.0f;
const u64 DRAW_OBJECT                 = 0x10000;
const u64 ACTIVE                      = 0x8;
const s32 QUERY_SHOT_HIT              = 5;
} // namespace

/**
 * @note Address: 0x800E6FD0
 * @note Size: 0x560
 */
extern "C" s32 fn_800E6FD0(XObjArmy* army, s32 count, s32* args)
{
	if (count < 1) {
		return -1;
	}

	switch (args[0]) {
	case ARMY_SET_BOUNDS:
		lbl_8065B2A8   = 0;
		lbl_8037E458.x = args[1] / SCRIPT_UNITS_PER_WORLD_UNIT;
		lbl_8037E458.y = args[2] / SCRIPT_UNITS_PER_WORLD_UNIT;
		lbl_8037E458.z = args[3] / SCRIPT_UNITS_PER_WORLD_UNIT;
		lbl_8037E464.x = args[4] / SCRIPT_UNITS_PER_WORLD_UNIT;
		lbl_8037E464.y = args[5] / SCRIPT_UNITS_PER_WORLD_UNIT;
		lbl_8037E464.z = args[6] / SCRIPT_UNITS_PER_WORLD_UNIT;
		break;
	case ARMY_QUERY:
		if (args[1] == QUERY_SHOT_HIT) {
			return lbl_8065B2B0.mFlags & XObjArmy::SHOT_HIT;
		}
		return lbl_8065B2A8;
	case ARMY_CONTROL:
		switch (args[1]) {
		case ARMY_DEPLOY: {
			Vec position;
			position.x = lbl_8037E458.x + (lbl_8037E464.x - lbl_8037E458.x) * HSD_Randf();
			position.y = lbl_8037E458.y + (lbl_8037E464.y - lbl_8037E458.y) * HSD_Randf();
			position.z = lbl_8037E458.z + (lbl_8037E464.z - lbl_8037E458.z) * HSD_Randf();
			army->SetPos(position, 0);
			army->mStatus.mFlags |= DRAW_OBJECT | ACTIVE;
			army->mNext = 1;
			army->mStep = 0;
			army->mFunc = lbl_8022A6A4;
			break;
		}
		case ARMY_END_ACTION:
			army->mStep = 0;
			army->mFunc = lbl_8022A6B0[1];
			break;
		case ARMY_STOP:
			army->mStep = 0;
			army->mFunc = NULL;
			break;
		case ARMY_SET_HIT_TARGET:
			// The retail event uses the third slot when at least two arguments are present.
			if (count >= 2) {
				lbl_8065B2AC = args[2] < 0 ? NULL : lbl_8025C400.GetObject(args[2]);
			}
			break;
		case ARMY_QUIET_SHOTS:
			if (count >= 3 && args[2] == 0) {
				army->mFlags.mFlags |= XObjArmy::QUIET_SHOTS;
			} else {
				army->mFlags.mFlags &= ~XObjArmy::QUIET_SHOTS;
			}
			break;
		case ARMY_CLEAR_SHOT_HIT:
			lbl_8065B2B0.mFlags &= ~XObjArmy::SHOT_HIT;
			break;
		case ARMY_SKIP_ANIM_7:
			if (count < 3 || args[2] == 0) {
				lbl_8065B2B0.mFlags |= XObjArmy::SKIP_ANIM_7;
			} else {
				lbl_8065B2B0.mFlags &= ~XObjArmy::SKIP_ANIM_7;
			}
			break;
		}
		break;
	case ARMY_SHOOT_AT:
		army->mShotTarget.x = args[1] / SCRIPT_UNITS_PER_WORLD_UNIT;
		army->mShotTarget.y = args[2] / SCRIPT_UNITS_PER_WORLD_UNIT;
		army->mShotTarget.z = args[3] / SCRIPT_UNITS_PER_WORLD_UNIT;
		army->mNext         = 2;
		army->mStep         = 0;
		army->mFunc         = lbl_8022A6B0[0];
		break;
	case ARMY_SOUND_VOLUME:
		if (args[1] != 0) {
			army->mFlags.mFlags |= XObjArmy::FULL_SOUND_VOLUME;
		} else {
			army->mFlags.mFlags &= ~XObjArmy::FULL_SOUND_VOLUME;
		}
		break;
	}
	return 0;
}
