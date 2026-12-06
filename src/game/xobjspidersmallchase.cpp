#include "game/xobjspidersmall.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/hsd_cobj.h"
#include "game/xchr.h"

#include <stdlib.h>
#include <sysdolphin/controller.h>

extern "C" {
f32 fn_800A0414(XObjChr* player);
u8 fn_800D4B60(XActLift* action);
void fn_800F54B4(XObjSpiderSmall* spider);
s32 GetSmallSpiderGripDuration();
f32 fn_800F841C(const Vec* a, const Vec* b);
f32 fn_800F8520(const Vec* a, const Vec* b);
}

namespace {
const u64 GAME_RUNNING          = 0x1;
const u64 GAME_STOPPED          = 0x22;
const u64 OBJECT_VISIBLE        = 0x10000;
const u64 AIRBORNE              = 0x4000000000000ULL;
const u32 STEP_HEIGHT           = 0x8;
const u32 EMERGED               = 0x40;
const u32 INVULNERABLE          = 0x8000;
const u32 VANISH_AFTER_TRANSFER = 0x40000;
const u32 DEFEATED              = 0x80000;
const u32 SHADOW_ACTIVE         = 0x100000;
const u32 GRABBING_PLAYER       = 0x800000;
const u32 SHAKE_DIRECTIONS      = HSD_PAD_STICK_UP | HSD_PAD_STICK_DOWN | HSD_PAD_STICK_LEFT | HSD_PAD_STICK_RIGHT;
const u8 NO_EFFECT_SLOT         = 255;

enum Animation {
	ANIM_IDLE          = 1,
	ANIM_WALK          = 2,
	ANIM_PREPARE_JUMP  = 3,
	ANIM_JUMP          = 4,
	ANIM_GRAB          = 5,
	ANIM_DROP          = 6,
	ANIM_LAND          = 7,
	ANIM_JUMP_IN_PLACE = 12,
};

namespace ScriptedTransferStep {
enum {
	START            = 0,
	FALL             = 1,
	WAIT_FOR_LANDING = 2,
	RETREAT          = 10,
	SHRINK           = 11,
	WAIT_FOR_EFFECT  = 12,
};
}

namespace ChaseStep {
enum {
	FIND_PLAYER                 = 0,
	APPROACH_PLAYER             = 1,
	PREPARE_JUMP                = 2,
	HOLD_PLAYER                 = 4,
	FALL_AFTER_GRAB             = 5,
	RECOVER_AFTER_GRAB          = 6,
	JUMP_TOWARD_PLAYER          = 10,
	FALL_TOWARD_PLAYER          = 11,
	WAIT_FOR_LANDING            = 12,
	JUMP_IN_PLACE               = 22,
	FALL_IN_PLACE               = 23,
	WAIT_FOR_IN_PLACE_LANDING   = 24,
	FALL_DURING_EVENT           = 30,
	WAIT_FOR_EVENT_LANDING      = 31,
	RETREAT_DURING_EVENT        = 32,
	WAIT_FOR_EVENT              = 33,
	START_TRANSFER              = 100,
	SHRINK                      = 101,
	WAIT_FOR_TRANSFER           = 102,
	CHOOSE_TRANSFER_DESTINATION = 103,
	GROW                        = 104,
	WAIT_FOR_REAPPEARANCE       = 105,
	INACTIVE                    = 1000,
};
}

inline void PlayAnimation(XObjSpiderSmall* spider, Animation animation, BOOL restart = FALSE, f32 rate = 1.0f)
{
	spider->SetAnim(animation, restart, NULL, NULL, NULL, 0.0f, rate, 0.0f, 10.0f);
}

inline bool IsAnimationEnding(HSD_JObj* joint, u32 frames)
{
	HSD_AObj* animation = GetAObj(joint);
	const f32 end       = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
	animation           = GetAObj(joint);
	const f32 current   = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
	return end - (f32)frames <= current;
}

inline void SetPositionAround(Vec& position, const Vec& origin, f32 direction, f32 radius, f32 y)
{
	position.x = origin.x + radius * (f32)sin(direction);
	position.y = y;
	position.z = origin.z + radius * (f32)cos(direction);
}

inline f32 DirectionTo(const Vec& start, const Vec& target)
{
	return (f32)atan2(target.x - start.x, target.z - start.z);
}

inline void ChooseTargetNearHome(XObjSpiderSmall* spider)
{
	spider->mSteeringTarget.x = (12.0f + spider->mHome.x) - (rand() % 2400) / 100.0f;
	spider->mSteeringTarget.y = spider->mHome.y;
	spider->mSteeringTarget.z = (12.0f + spider->mHome.z) - (rand() % 2400) / 100.0f;
}

inline void AccelerateFall(XObjSpiderSmall* spider, u32 frames)
{
	const f32 maxFallSpeed = -2.3f;
	if (spider->mHeightStep >= maxFallSpeed)
		spider->mHeightStep -= 0.36f * (f32)frames;
	else
		spider->mHeightStep = maxFallSpeed;
}

inline bool IsAtLandingHeight(const XObjSpiderSmall* spider, u32 frames)
{
	return spider->mMoveTranslate.y <= spider->mHome.y + (f32)frames;
}

inline void Land(XObjSpiderSmall* spider)
{
	spider->mHeightStep      = 0.0f;
	spider->mMoveTranslate.y = spider->mHome.y;
	PlayAnimation(spider, ANIM_LAND);
	spider->mSpeed = 0.0f;
	spider->mSpiderStatus.mFlags &= ~STEP_HEIGHT;
	spider->mStatus.mFlags &= ~AIRBORNE;
	++spider->mStep;
}

inline void BeginTransfer(XObjSpiderSmall* spider)
{
	spider->mSpiderStatus.mFlags |= INVULNERABLE;
	PlayAnimation(spider, ANIM_IDLE, FALSE, 0.0f);
	spider->mTransferScale = 1.0f;
	spider->SetScale(spider->mTransferScale, spider->mTransferScale, spider->mTransferScale, 0);
	const Vec position = spider->mMoveTranslate;
	fn_800F4DB8(&spider->mFx, &position);
	++spider->mStep;
}

inline void UpdateTransferScale(XObjSpiderSmall* spider, u32 frames, bool shrinking)
{
	if (shrinking)
		spider->mTransferScale -= 0.01f * (f32)frames;
	else
		spider->mTransferScale += 0.01f * (f32)frames;
	if (shrinking ? spider->mTransferScale <= 0.0f : spider->mTransferScale >= 1.0f) {
		spider->mTransferScale = shrinking ? 0.0f : 1.0f;
		spider->mTimer         = 210U / frames;
		++spider->mStep;
	}
	spider->SetScale(spider->mTransferScale, spider->mTransferScale, spider->mTransferScale, 0);
}

inline void HideAfterTransfer(XObjSpiderSmall* spider)
{
	spider->mTimer = 0;
	spider->mStatus.mFlags &= ~OBJECT_VISIBLE;
	spider->mSpiderStatus.mFlags |= DEFEATED;
	spider->mSpiderStatus.mFlags &= ~SHADOW_ACTIVE;
	if (spider->mFxIndex != NO_EFFECT_SLOT) {
		lbl_8037E940[spider->mFxIndex] = -1;
		spider->mFxModel               = NULL;
		spider->mFxIndex               = NO_EFFECT_SLOT;
	}
}

inline bool GameAcceptsMovementInput(const CGame& game)
{
	return (game.mStatus.mFlags & GAME_RUNNING) && !(game.mStatus.mFlags & GAME_STOPPED)
	    && ((game.mDvdStatus == 0 && game.mPrevDvdStatus == 0) || game.mDiskOk);
}

inline void GrabPlayer(XObjSpiderSmall* spider, CGame& game)
{
	spider->mStatus.mFlags |= AIRBORNE;
	spider->mSpeed           = 0.0f;
	spider->mHeightStep      = 0.0f;
	spider->mMoveTranslate.y = 10.0f + spider->mGripOffset.y;
	spider->mShakeStrength   = 1.0f;
	spider->mGripStrength    = 40.0f;
	spider->mStep            = ChaseStep::HOLD_PLAYER;
	spider->mSpiderStatus.mFlags |= GRABBING_PLAYER;
	++lbl_8065B2D8;
	game.mPlayer->_A40 = 0.4f;
	PlayAnimation(spider, ANIM_GRAB);
}

inline bool PlayerOutsideHomeHeight(const XObjSpiderSmall* spider, const Vec& playerPosition)
{
	return 12.0f + spider->mHome.y < playerPosition.y || playerPosition.y < spider->mHome.y - 12.0f;
}
} // namespace

/**
 * @note Address: 0x800F5934
 * @note Size: 0xAD4
 */
extern "C" void fn_800F5934(XObjSpiderSmall* spider, u32 frames)
{
	CGame& game              = lbl_8025C400;
	const Vec playerPosition = game.mPlayer->mMoveTranslate;
	const f32 playerHeading  = game.mPlayer->mMoveRotate.y;

	switch (spider->mStep) {
	case ScriptedTransferStep::START:
		if (spider->mSpiderStatus.Check(GRABBING_PLAYER) || spider->mMoveTranslate.y > spider->mHome.y) {
			const f32 radius = fn_800A0414(game.mPlayer);
			SetPositionAround(spider->mSteeringTarget, playerPosition, playerHeading + spider->mGripAngleOffset, radius, playerPosition.y);
			fn_800F54B4(spider);
			PlayAnimation(spider, ANIM_DROP);
			spider->mSpeed = 0.0f;
			spider->mStatus.mFlags |= AIRBORNE;
			AccelerateFall(spider, frames);
			spider->mStep = ScriptedTransferStep::FALL;
		} else {
			PlayAnimation(spider, ANIM_WALK, TRUE, 2.0f);
			spider->mTimer = 60U / frames;
			spider->mStep  = ScriptedTransferStep::RETREAT;
		}
		break;
	case ScriptedTransferStep::FALL:
		AccelerateFall(spider, frames);
		if (IsAtLandingHeight(spider, frames))
			Land(spider);
		break;
	case ScriptedTransferStep::WAIT_FOR_LANDING:
		if (IsAnimationEnding(spider->mJObj, frames)) {
			ChooseTargetNearHome(spider);
			PlayAnimation(spider, ANIM_WALK, TRUE, 2.0f);
			spider->mTimer = 60U / frames;
			spider->mStep  = ScriptedTransferStep::RETREAT;
		}
		break;
	case ScriptedTransferStep::RETREAT:
		spider->mSpeed          = 1.0f;
		spider->mSteeringTarget = playerPosition;
		spider->mHeading        = 3.1415927f + DirectionTo(spider->mMoveTranslate, spider->mSteeringTarget);
		if (--spider->mTimer < 0) {
			spider->mTurnSpeed = 0.0f;
			spider->mSpeed     = 0.0f;
			BeginTransfer(spider);
		}
		break;
	case ScriptedTransferStep::SHRINK:
		UpdateTransferScale(spider, frames, true);
		break;
	case ScriptedTransferStep::WAIT_FOR_EFFECT:
		if (spider->mFxIndex == NO_EFFECT_SLOT || fn_800F4C10(&spider->mFx, spider->mFxIndex, frames)) {
			HideAfterTransfer(spider);
			++spider->mStep;
		}
		break;
	}
}

/**
 * @note Address: 0x800F6408
 * @note Size: 0x2014
 */
extern "C" void fn_800F6408(XObjSpiderSmall* spider, u32 frames)
{
	CPad pad(0);
	CGame& game              = lbl_8025C400;
	const Vec playerPosition = game.mPlayer->mMoveTranslate;
	const f32 playerHeading  = game.mPlayer->mMoveRotate.y;

	switch (spider->mStep) {
	case ChaseStep::FIND_PLAYER:
		spider->mTurnSpeed = 0.0f;
		if (!(fn_800F8520(&playerPosition, &spider->mMoveTranslate) < 48.0f)) {
			spider->mStep = ChaseStep::START_TRANSFER;
		} else {
			spider->mSteeringTarget = playerPosition;
			PlayAnimation(spider, ANIM_WALK);
			++spider->mStep;
		}
		break;
	case ChaseStep::APPROACH_PLAYER: {
		spider->mSpeed          = 0.3f;
		spider->mSteeringTarget = playerPosition;
		spider->mHeading        = DirectionTo(spider->mMoveTranslate, spider->mSteeringTarget);
		const f32 distance      = fn_800F8520(&spider->mSteeringTarget, &spider->mMoveTranslate);
		if (!(distance < 20.0f)) {
			if (distance >= 64.0f || PlayerOutsideHomeHeight(spider, playerPosition))
				spider->mStep = ChaseStep::START_TRANSFER;
		} else {
			spider->mSpeed = 0.0f;
			PlayAnimation(spider, ANIM_PREPARE_JUMP);
			spider->mTimer = GetSmallSpiderGripDuration();
			++spider->mStep;
		}
		break;
	}
	case ChaseStep::PREPARE_JUMP: {
		if (!IsAnimationEnding(spider->mJObj, frames) || --spider->mTimer >= 0)
			break;
		spider->mSteeringTarget = playerPosition;
		if (fn_800F8520(&spider->mSteeringTarget, &spider->mMoveTranslate) >= 20.0f) {
			PlayAnimation(spider, ANIM_JUMP_IN_PLACE);
			spider->mSpiderStatus.mFlags |= STEP_HEIGHT;
			spider->mSteeringTarget = spider->mMoveTranslate;
			spider->mSpeed          = 0.08f;
			spider->mStep           = ChaseStep::JUMP_IN_PLACE;
		} else {
			const f32 radius = fn_800A0414(game.mPlayer);
			PlayAnimation(spider, ANIM_JUMP);
			spider->mSpiderStatus.mFlags |= STEP_HEIGHT;
			spider->mGripAngleOffset  = DEG2RAD * (rand() % 360);
			spider->mGripOffset.x     = radius * (f32)sin(spider->mGripAngleOffset);
			spider->mGripOffset.y     = (-rand() % 800) / 100;
			spider->mGripOffset.z     = radius * (f32)cos(spider->mGripAngleOffset);
			spider->mSteeringTarget.x = playerPosition.x + radius * (f32)sin(spider->mGripAngleOffset);
			spider->mSteeringTarget.y = playerPosition.y + (-rand() % 800) / 100;
			spider->mSteeringTarget.z = playerPosition.z + radius * (f32)cos(spider->mGripAngleOffset);
			spider->mSpeed            = fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) / 20.0f;
			if (spider->mSpeed < 0.08f)
				spider->mSpeed = 0.08f;
			else if (spider->mSpeed > 1.1f)
				spider->mSpeed = 1.1f;
			spider->mStatus.mFlags |= AIRBORNE;
			spider->mStep = ChaseStep::JUMP_TOWARD_PLAYER;
		}
		spider->mHeightStep = 4.0f;
		spider->mHeading    = DirectionTo(spider->mMoveTranslate, spider->mSteeringTarget);
		spider->mSpiderStatus.mFlags &= ~1U;
		break;
	}
	case ChaseStep::HOLD_PLAYER: {
		spider->_AA8              = 0;
		const f32 radius          = fn_800A0414(game.mPlayer);
		const f32 attachmentAngle = playerHeading + spider->mGripAngleOffset;
		SetPositionAround(spider->mMoveTranslate, playerPosition, attachmentAngle, radius,
		                  10.0f + playerPosition.y + spider->mGripOffset.y);
		spider->mHeading = DirectionTo(spider->mMoveTranslate, playerPosition);

		if (GameAcceptsMovementInput(game) && (pad.mPad->mTrigger & SHAKE_DIRECTIONS)) {
			spider->mGripStrength -= spider->mShakeStrength;
			spider->mShakeStrength = 8.0f;
		}
		if (spider->mShakeStrength > 1.0f)
			spider->mShakeStrength -= 1.0f;

		if (game._5D080 != NULL) {
			SetPositionAround(spider->mSteeringTarget, playerPosition, attachmentAngle, radius, playerPosition.y);
			fn_800F54B4(spider);
			PlayAnimation(spider, ANIM_DROP);
			spider->mSpeed = 0.0f;
			spider->mStatus.mFlags |= AIRBORNE;
			spider->mStep = ChaseStep::FALL_DURING_EVENT;
		} else if (fabs(playerPosition.y - spider->mHome.y) > 10.0f) {
			fn_800F54B4(spider);
			spider->mSpiderStatus.mFlags |= 0x2000;
			spider->SetState(7);
		} else if (spider->mGripStrength <= 0.0f || fn_800D4B60(&game.mPlayer->mLift)) {
			const f32 distance  = (20.0f + radius) + (rand() % 3000) / 100.0f;
			const f32 direction = 3.1415927f + DirectionTo(spider->mMoveTranslate, playerPosition);
			SetPositionAround(spider->mSteeringTarget, playerPosition, direction, distance, playerPosition.y);
			fn_800F54B4(spider);
			PlayAnimation(spider, ANIM_DROP);
			spider->mSpeed = 1.0f;
			spider->mStatus.mFlags |= AIRBORNE;
			if (radius >= 2.0f)
				spider->_AA8 = 1;
			++spider->mStep;
		}
		break;
	}
	case ChaseStep::FALL_AFTER_GRAB: {
		spider->mHeightStep -= 0.08f * (f32)frames;
		const bool reachedHeight = IsAtLandingHeight(spider, frames);
		if (reachedHeight) {
			spider->mHeightStep      = 0.0f;
			spider->mMoveTranslate.y = spider->mHome.y;
		}
		spider->mHeading = DirectionTo(spider->mMoveTranslate, spider->mSteeringTarget);
		if (fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 0.5f * (f32)frames) {
			spider->mSpeed = 0.0f;
			if (reachedHeight) {
				PlayAnimation(spider, ANIM_LAND);
				++spider->mStep;
			}
		}
		break;
	}
	case ChaseStep::RECOVER_AFTER_GRAB:
		if (++spider->mTimer % 30 < 15) {
			spider->vf12C(1, 0, 128, 0, 0.0f);
			spider->vf12C(1, 128, 0, 0, 0.0f);
		} else {
			spider->vf12C(1, 0, 0, 0, 0.0f);
		}
		if (IsAnimationEnding(spider->mJObj, frames)) {
			spider->vf12C(1, 0, 0, 0, 0.0f);
			spider->mTimer = 0;
			if (--spider->mHitPoints <= 0)
				spider->mHitPoints = 0;
			spider->mSpiderStatus.mFlags &= ~INVULNERABLE;
			if (spider->mHitPoints == 0) {
				spider->SetState(XObjSpiderSmall::STATE_DEFEAT);
			} else {
				spider->mStep = ChaseStep::FIND_PLAYER;
				spider->mSpiderStatus.mFlags &= ~STEP_HEIGHT;
				PlayAnimation(spider, ANIM_IDLE);
				spider->mTimer = rand() % 30 + 30;
			}
		}
		break;
	case ChaseStep::JUMP_TOWARD_PLAYER:
	case ChaseStep::FALL_TOWARD_PLAYER: {
		const f32 distance   = fn_800F8520(&playerPosition, &spider->mMoveTranslate);
		const f32 nearPlayer = 12.0f + fn_800A0414(game.mPlayer);
		if (distance < nearPlayer - 1.5f)
			spider->mStatus.mFlags |= AIRBORNE;
		const f32 grabRange = 8.0f + fn_800A0414(game.mPlayer);
		if (distance < grabRange - 1.5f) {
			GrabPlayer(spider, game);
		} else if (spider->mStep == ChaseStep::JUMP_TOWARD_PLAYER) {
			if (!(fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 2.0f))
				AccelerateFall(spider, frames);
			else {
				PlayAnimation(spider, ANIM_DROP);
				++spider->mStep;
			}
		} else {
			AccelerateFall(spider, frames);
			if (IsAtLandingHeight(spider, frames))
				Land(spider);
		}
		break;
	}
	case ChaseStep::WAIT_FOR_LANDING:
		if (IsAnimationEnding(spider->mJObj, frames)) {
			spider->mStep = ChaseStep::FIND_PLAYER;
			PlayAnimation(spider, ANIM_IDLE);
			spider->mTimer = rand() % 30 + 30;
		}
		break;
	case ChaseStep::JUMP_IN_PLACE:
		if (!(fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 2.0f))
			AccelerateFall(spider, frames);
		else
			++spider->mStep;
		break;
	case ChaseStep::FALL_IN_PLACE:
		AccelerateFall(spider, frames);
		if (IsAtLandingHeight(spider, frames))
			Land(spider);
		break;
	case ChaseStep::WAIT_FOR_IN_PLACE_LANDING:
		if (IsAnimationEnding(spider->mJObj, frames)) {
			PlayAnimation(spider, ANIM_IDLE);
			spider->mTimer = rand() % 30 + 30;
			spider->mStep  = ChaseStep::FIND_PLAYER;
		}
		break;
	case ChaseStep::FALL_DURING_EVENT:
		spider->mHeightStep -= 0.08f;
		if (spider->mMoveTranslate.y <= spider->mHome.y) {
			spider->mHeightStep      = 0.0f;
			spider->mMoveTranslate.y = spider->mHome.y;
			PlayAnimation(spider, ANIM_LAND);
			spider->mStep = ChaseStep::WAIT_FOR_EVENT_LANDING;
		}
		break;
	case ChaseStep::WAIT_FOR_EVENT_LANDING:
		if (IsAnimationEnding(spider->mJObj, frames)) {
			ChooseTargetNearHome(spider);
			spider->mStep  = ChaseStep::RETREAT_DURING_EVENT;
			spider->mSpeed = 0.3f;
			PlayAnimation(spider, ANIM_WALK);
		}
		break;
	case ChaseStep::RETREAT_DURING_EVENT:
		spider->mHeading = DirectionTo(spider->mMoveTranslate, spider->mSteeringTarget);
		if (!(fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 2.0f)) {
			if (game._5D080 == NULL)
				spider->mStep = ChaseStep::FIND_PLAYER;
		} else {
			spider->mStep  = ChaseStep::WAIT_FOR_EVENT;
			spider->mSpeed = 0.0f;
			spider->mTimer = rand() % 30 + 30;
			PlayAnimation(spider, ANIM_IDLE);
		}
		break;
	case ChaseStep::WAIT_FOR_EVENT:
		if (game._5D080 == NULL)
			spider->mStep = ChaseStep::FIND_PLAYER;
		break;
	case ChaseStep::START_TRANSFER:
		spider->mTurnSpeed = 0.0f;
		spider->mSpeed     = 0.0f;
		BeginTransfer(spider);
		break;
	case ChaseStep::SHRINK:
		UpdateTransferScale(spider, frames, true);
		break;
	case ChaseStep::WAIT_FOR_TRANSFER:
		if (spider->mFxIndex == NO_EFFECT_SLOT || fn_800F4C10(&spider->mFx, spider->mFxIndex, frames)) {
			spider->mTimer = rand() % 30 + 30;
			++spider->mStep;
		}
		break;
	case ChaseStep::CHOOSE_TRANSFER_DESTINATION: {
		if (--spider->mTimer >= 0)
			break;
		--spider->mTransferAttempts;
		if (PlayerOutsideHomeHeight(spider, playerPosition) || game._5D080 != NULL || spider->mTransferAttempts < 0
		    || game.mTimeState.mDuration == 0.0f) {
			spider->mMoveTranslate.Set(spider->mHome);
			spider->mTransferAttempts = 0;
			spider->mTimer            = 0;
			if (!spider->mSpiderStatus.Check(VANISH_AFTER_TRANSFER)) {
				spider->SetState(5);
				spider->mSpiderStatus.mFlags &= ~EMERGED;
				lbl_8037E7D0.mStatus[game.mStage][spider->_AB4].mFlags &= ~EMERGED;
			} else {
				HideAfterTransfer(spider);
				spider->mStep = ChaseStep::INACTIVE;
			}
		} else {
			const f32 distance       = 10.0f + fn_800A0414(game.mPlayer);
			spider->mGripAngleOffset = DEG2RAD * (rand() % 360);
			SetPositionAround(spider->mMoveTranslate, playerPosition, playerHeading + spider->mGripAngleOffset, distance, spider->mHome.y);
			spider->mHeading   = DirectionTo(spider->mMoveTranslate, playerPosition);
			const Vec position = spider->mMoveTranslate;
			fn_800F4DB8(&spider->mFx, &position);
			++spider->mStep;
		}
		break;
	}
	case ChaseStep::GROW:
		UpdateTransferScale(spider, frames, false);
		break;
	case ChaseStep::WAIT_FOR_REAPPEARANCE:
		if (spider->mFxIndex == NO_EFFECT_SLOT || fn_800F4C10(&spider->mFx, spider->mFxIndex, frames)) {
			spider->mSpiderStatus.mFlags &= ~INVULNERABLE;
			spider->mStep = ChaseStep::FIND_PLAYER;
		}
		break;
	}
}
