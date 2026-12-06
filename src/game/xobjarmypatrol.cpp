#include "game/xobjarmy.h"
#include "game/cgame.h"
#include "game/xchr.h"

extern "C" {
#include <dolphin/mtx/vec.h>
#include <sysdolphin/random.h>

extern Vec lbl_8037E458;
extern Vec lbl_8037E464;
void fn_800E7530(XObjArmy* army);
}

namespace {
enum PatrolStep {
	CHOOSE_DESTINATION    = 0,
	PATROL_TO_DESTINATION = 1,
	BEGIN_SIDESTEP        = 2,
	FINISH_SIDESTEP       = 3,
	APPROACH_PLAYER       = 10,
	FINISH_APPROACH       = 11,
	READY_TO_FIRE         = 12,
	AIM_AND_FIRE          = 13,
	FINISH_SHOT           = 14,
};

const s32 ARMY_POOL_INDEX    = 16 - 3;
const s32 SOLDIER_COUNT      = 21;
const f32 ATTACK_DISTANCE    = 40.0f;
const f32 PATROL_SPEED       = 0.4f;
const f32 AIM_TURN_RATE      = 0.05f;
const f32 APPROACH_ALIGNMENT = 20.0f * DEG2RAD;
// These two angles are passed to cos directly in the retail patrol.
const f64 READY_ALIGNMENT  = 20.0;
const f64 REPEAT_ALIGNMENT = 45.0;

inline bool IsOutsidePatrolBounds(const Vec& position)
{
	return position.x < lbl_8037E458.x || lbl_8037E464.x < position.x || position.z < lbl_8037E458.z || lbl_8037E464.z < position.z;
}

inline bool FacesPlayer(const XObjArmy* army, f32 heading, f64 tolerance)
{
	const f32 alignment = (f32)cos(heading - HSD_JObjGetRotationY(army->mJObj));
	return (f32)cos(tolerance) < alignment;
}

inline bool SoldierInPath(const XObjArmy* army, Vec& point)
{
	const XObjPool& pool = lbl_8025C400.mPools[ARMY_POOL_INDEX];
	for (s32 i = army->_258 + 1; i < SOLDIER_COUNT; ++i) {
		XObjArmy* other = (XObjArmy*)(pool.mObjects + i * pool.mStride);
		if (!(other->mStatus.mFlags & 1ULL) || (other->mFlags.mFlags & XObjArmy::IGNORE_HITS)) {
			continue;
		}
		if (5.0f < Abs(army->mMoveTranslate.y - other->mMoveTranslate.y)) {
			continue;
		}
		if (7.5f < PSVECDistance(&point, &other->mMoveTranslate)) {
			continue;
		}
		return true;
	}
	return false;
}
} // namespace

/**
 * @note Address: 0x800E86F8
 * @note Size: 0x1114
 */
extern "C" void fn_800E86F8(XObjArmy* army)
{
	XObjChr* player                  = lbl_8025C400.mPlayer;
	const f32 playerHeading          = XObjArmy::FacingAngle(army->mMoveTranslate, player->mMoveTranslate);
	const f32 playerDistance         = PSVECDistance(&army->mMoveTranslate, &player->mMoveTranslate);
	const f32 playerHeightDifference = player->mMoveTranslate.y - army->mMoveTranslate.y;
	const CVec playerOnArmyPlane(player->mMoveTranslate.x, army->mMoveTranslate.y, player->mMoveTranslate.z);

	switch (army->mStep) {
	case CHOOSE_DESTINATION: {
		CVec destination;
		destination.x = lbl_8037E458.x + (lbl_8037E464.x - lbl_8037E458.x) * HSD_Randf();
		destination.y = lbl_8037E458.y;
		destination.z = lbl_8037E458.z + (lbl_8037E464.z - lbl_8037E458.z) * HSD_Randf();
		army->SetAnim(3, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		army->SetMoveDir(destination, PATROL_SPEED);
		army->SetRotateY(XObjArmy::FacingAngle(army->mMoveTranslate, destination), 0.5f);
		++army->mStep;
		break;
	}
	case PATROL_TO_DESTINATION:
		if (PSVECDistance(&army->mMoveTranslate, &army->mMoveTranslate.mTarget) < 0.1f) {
			if (!IsOutsidePatrolBounds(playerOnArmyPlane) && HSD_Randi(100) < 75) {
				++army->mStep;
			} else {
				army->mStep = CHOOSE_DESTINATION;
			}
		} else if (playerDistance < 80.0f && Abs(playerHeightDifference) < 10.0f) {
			if (FacesPlayer(army, playerHeading, APPROACH_ALIGNMENT)) {
				army->mStep = APPROACH_PLAYER;
			} else if (playerDistance < ATTACK_DISTANCE) {
				++army->mStep;
			}
		}
		break;
	case BEGIN_SIDESTEP: {
		army->SetAnim(5, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		CVec destination = army->mMoveTranslate;
		const f32 side   = HSD_JObjGetRotationY(army->mJObj) + HALF_PI;
		destination.x += 50.0f * (f32)sin(side);
		destination.z += 50.0f * (f32)cos(side);
		army->SetMoveDir(destination, PATROL_SPEED);
		++army->mStep;
		break;
	}
	case FINISH_SIDESTEP:
	case FINISH_APPROACH: {
		CVec ahead             = army->mMoveTranslate;
		const f32 yaw          = HSD_JObjGetRotationY(army->mJObj);
		const bool approaching = army->mStep == FINISH_APPROACH;
		const f32 direction    = approaching ? yaw : yaw + HALF_PI;
		ahead.x += 5.0f * (f32)sin(direction);
		ahead.z += 5.0f * (f32)cos(direction);
		if (SoldierInPath(army, ahead)) {
			army->SetMoveDir(army->mMoveTranslate, 1.0f);
		}
		const f32 end = army->EndFrame();
		if (end <= army->CurrentFrame()) {
			if (approaching && !(lbl_8065B2B0.mFlags & XObjArmy::SKIP_ANIM_7) && FacesPlayer(army, playerHeading, READY_ALIGNMENT)
			    && HSD_Randi(100) < 30) {
				army->SetAnim(7, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
				army->SetMoveDir(army->mMoveTranslate, 1.0f);
				++army->mStep;
			} else {
				army->mStep = CHOOSE_DESTINATION;
			}
		}
		break;
	}
	case APPROACH_PLAYER:
		army->SetAnim(4, TRUE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		army->SetRotateY(playerHeading, 0.5f);
		army->SetMoveDir(playerOnArmyPlane, 0.5f);
		++army->mStep;
		break;
	case READY_TO_FIRE: {
		const f32 end = army->EndFrame();
		if (end <= army->CurrentFrame()) {
			army->SetRotateY(playerHeading, AIM_TURN_RATE);
			army->SetAnim(9, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			++army->mStep;
		}
		break;
	}
	case AIM_AND_FIRE:
		army->SetRotateY(playerHeading, AIM_TURN_RATE);
		if (20.0f <= army->CurrentFrame()) {
			fn_800E7530(army);
			++army->mStep;
		}
		break;
	case FINISH_SHOT: {
		const f32 end = army->EndFrame();
		if (end <= army->CurrentFrame() || (GetAObj(army->mJObj)->flags & AOBJ_REWINDED)) {
			if (playerDistance < ATTACK_DISTANCE && FacesPlayer(army, playerHeading, REPEAT_ALIGNMENT)) {
				army->mStep = APPROACH_PLAYER;
			} else {
				army->mStep = CHOOSE_DESTINATION;
			}
		}
		break;
	}
	}
}
