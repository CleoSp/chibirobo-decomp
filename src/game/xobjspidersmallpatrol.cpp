#include "game/xobjspidersmall.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/hsd_cobj.h"
#include "game/video.h"
#include "game/xchr.h"

#include <stdlib.h>
#include <sysdolphin/controller.h>

extern "C" {
f32 fn_800A0414(XObjChr* player);
u8 fn_800D4B60(XActLift* action);
void fn_80068C8C(f32* value, f32* target, f32 step);
void fn_800F54B4(XObjSpiderSmall* spider);
s32 GetSmallSpiderGripDuration();
BOOL fn_800F5690(XObjSpiderSmall* spider);
BOOL fn_800F57C0(XObjSpiderSmall* spider);
f32 fn_800F841C(const Vec* a, const Vec* b);
f32 fn_800F8520(const Vec* a, const Vec* b);

extern XObjFloor* lbl_8065A798[2];
}

namespace {
const u64 OBJECT_VISIBLE       = 0x10000;
const u64 AIRBORNE             = 0x4000000000000ULL;
const u32 HIT                  = 0x1;
const u32 STEP_HEIGHT          = 0x8;
const u32 ALLOW_CHASE_TRANSFER = 0x20;
const u32 EMERGED              = 0x40;
const u32 RETURN_HOME          = 0x2000;
const u32 INVULNERABLE         = 0x8000;
const u32 SCRIPTED_EMERGENCE   = 0x40000;
const u32 DEFEATED             = 0x80000;
const u32 SHADOW_ACTIVE        = 0x100000;
const u32 GRABBING_PLAYER      = 0x800000;
const u32 SHAKE_DIRECTIONS     = HSD_PAD_STICK_UP | HSD_PAD_STICK_DOWN | HSD_PAD_STICK_LEFT | HSD_PAD_STICK_RIGHT;
const u8 NO_EFFECT_SLOT        = 255;

enum State {
	PATROL         = 3,
	WAIT_TO_EMERGE = 5,
	RETREAT        = 7,
	CHASE_TRANSFER = 8,
};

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

enum PatrolStep {
	WAIT                   = 0,
	APPROACH               = 1,
	PREPARE_ATTACK         = 2,
	HOLD_PLAYER            = 4,
	DROP_FROM_PLAYER       = 5,
	RECOVER_FROM_DROP      = 6,
	JUMP_TOWARD_PLAYER     = 10,
	FALL_TOWARD_PLAYER     = 11,
	WAIT_FOR_LANDING       = 12,
	WANDER                 = 20,
	PREPARE_WANDER_HOP     = 21,
	HOP                    = 22,
	FALL_FROM_HOP          = 23,
	WAIT_FOR_HOP_LANDING   = 24,
	DROP_DURING_EVENT      = 30,
	WAIT_FOR_EVENT_LANDING = 31,
	RETREAT_DURING_EVENT   = 32,
	WAIT_FOR_EVENT_END     = 33,
};

inline void PlayAnimation(XObjSpiderSmall* spider, Animation animation, f32 rate = 1.0f)
{
	spider->SetAnim(animation, FALSE, NULL, NULL, NULL, 0.0f, rate, 0.0f, 10.0f);
}

inline bool IsAnimationEnding(const XObjSpiderSmall* spider, u32 frames)
{
	HSD_AObj* animation = GetAObj(spider->mJObj);
	const f32 end       = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
	animation           = GetAObj(spider->mJObj);
	const f32 current   = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
	return end - (f32)frames <= current;
}

inline bool IsTransferEnding(XObjSpiderSmall* spider, u32 frames)
{
	return spider->mFxIndex == NO_EFFECT_SLOT || fn_800F4C10(&spider->mFx, spider->mFxIndex, frames);
}

inline s32 PlayerGraceUpdates(u32 frames)
{
#if defined(VERSION_PAL)
	const u32 graceFrames = 3U * lbl_80660D4C;
#else
	const u32 graceFrames = 180;
#endif
	return graceFrames / frames;
}

inline bool InsideWalkArea(const XObjSpiderSmall* spider, const Vec& position)
{
	const f32 radius = spider->mRadius;
	return !(position.x < spider->mAreaPos.x + radius || spider->mAreaPos.x + spider->mAreaWidth - radius < position.x
	         || position.z < spider->mAreaPos.z + radius || spider->mAreaPos.z + spider->mAreaDepth - radius < position.z);
}

inline void ApplyScale(XObjSpiderSmall* spider)
{
	const f32 scale = spider->mTransferScale;
	spider->SetScale(scale, scale, scale, 0);
}

inline void StepTransferScale(XObjSpiderSmall* spider, u32 frames, bool shrinking)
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
	ApplyScale(spider);
}

inline void StartTransferEffect(XObjSpiderSmall* spider)
{
	const Vec position = spider->mMoveTranslate;
	fn_800F4DB8(&spider->mFx, &position);
}

inline void AccelerateFall(XObjSpiderSmall* spider, u32 frames)
{
	if (spider->mHeightStep >= -2.3f)
		spider->mHeightStep -= 0.36f * (f32)frames;
	else
		spider->mHeightStep = -2.3f;
}

inline f32 DirectionTo(const Vec& from, const Vec& to)
{
	return (f32)atan2(to.x - from.x, to.z - from.z);
}

inline void FaceTarget(XObjSpiderSmall* spider)
{
	spider->mHeading = DirectionTo(spider->mMoveTranslate, spider->mSteeringTarget);
}

inline void SetPositionAround(Vec& position, const Vec& origin, f32 direction, f32 radius, f32 y)
{
	position.x = origin.x + radius * (f32)sin(direction);
	position.y = y;
	position.z = origin.z + radius * (f32)cos(direction);
}

inline void LandAtHomeHeight(XObjSpiderSmall* spider)
{
	spider->mHeightStep      = 0.0f;
	spider->mMoveTranslate.y = spider->mHome.y;
	PlayAnimation(spider, ANIM_LAND);
	spider->mSpeed = 0.0f;
	spider->mSpiderStatus.mFlags &= ~STEP_HEIGHT;
	spider->mStatus.mFlags &= ~AIRBORNE;
	++spider->mStep;
}
} // namespace

/**
 * @note Address: 0x800F8634
 * @note Size: 0x784
 */
extern "C" void fn_800F8634(XObjSpiderSmall* spider, u32 frames)
{
	switch (spider->mStep) {
	case 0:
		spider->mTurnSpeed = 0.0f;
		spider->mSpeed     = 0.0f;
		spider->mSpiderStatus.mFlags |= INVULNERABLE;
		PlayAnimation(spider, ANIM_IDLE, 0.0f);
		spider->mTransferScale = 1.0f;
		ApplyScale(spider);
		StartTransferEffect(spider);
		++spider->mStep;
		break;
	case 1:
		StepTransferScale(spider, frames, true);
		break;
	case 2:
		if (!IsTransferEnding(spider, frames))
			break;
		if (spider->mSpiderStatus.Check(SCRIPTED_EMERGENCE)) {
			++spider->mStep;
			spider->mTimer = 0;
			spider->mStatus.mFlags &= ~OBJECT_VISIBLE;
			spider->mSpiderStatus.mFlags |= DEFEATED;
			spider->mSpiderStatus.mFlags &= ~SHADOW_ACTIVE;
			if (spider->mFxIndex != NO_EFFECT_SLOT) {
				lbl_8037E940[spider->mFxIndex] = -1;
				spider->mFxModel               = NULL;
				spider->mFxIndex               = NO_EFFECT_SLOT;
			}
		} else {
			if (spider->mSpiderStatus.Check(RETURN_HOME)) {
				spider->mMoveTranslate.Set(spider->mHome);
				spider->mSpiderStatus.mFlags &= ~RETURN_HOME;
			}
			spider->SetState(WAIT_TO_EMERGE);
			spider->mSpiderStatus.mFlags &= ~(EMERGED | ALLOW_CHASE_TRANSFER);
			lbl_8037E97C[lbl_8025C400.mStage][spider->_AB4].mFlags &= ~EMERGED;
		}
		break;
	}
}

/**
 * @note Address: 0x800F8DB8
 * @note Size: 0x598
 */
extern "C" void fn_800F8DB8(XObjSpiderSmall* spider, u32 frames)
{
	switch (spider->mStep) {
	case 0:
		spider->mSpiderStatus.mFlags |= INVULNERABLE;
		PlayAnimation(spider, ANIM_IDLE, 0.0f);
		spider->mTransferScale = 0.0f;
		spider->mTargetScale   = 0.0f;
		if (spider->mSpiderStatus.Check(SCRIPTED_EMERGENCE)) {
			spider->mTimer = 2U / frames;
			++spider->mStep;
		}
		break;
	case 1:
		if (--spider->mTimer < 0) {
			spider->mSpeed       = 0.0f;
			spider->mTargetScale = 1.0f;
			PlayAnimation(spider, ANIM_JUMP_IN_PLACE);
			spider->mSpiderStatus.mFlags |= STEP_HEIGHT;
			spider->mSteeringTarget = spider->mMoveTranslate;
			spider->mSpeed          = 0.0f;
			spider->mHeightStep     = 4.0f;
			FaceTarget(spider);
			spider->mSpiderStatus.mFlags &= ~HIT;
			++spider->mStep;
		}
		break;
	case 2:
		AccelerateFall(spider, frames);
		if (spider->mMoveTranslate.y <= spider->mHome.y + (f32)frames)
			LandAtHomeHeight(spider);
		break;
	case 3:
		if (IsAnimationEnding(spider, frames)) {
			PlayAnimation(spider, ANIM_IDLE);
			// Retail consumes a random number before SetState resets the timer.
			rand();
			spider->mSpiderStatus.mFlags &= ~INVULNERABLE;
			spider->SetState(PATROL);
			spider->mStatus.mFlags &= ~AIRBORNE;
			spider->mSpiderStatus.mFlags |= EMERGED;
		}
		break;
	}
	fn_80068C8C(&spider->mTransferScale, &spider->mTargetScale, 0.08f * (f32)frames);
	ApplyScale(spider);
}

/**
 * @note Address: 0x800F9350
 * @note Size: 0x750
 */
extern "C" void fn_800F9350(XObjSpiderSmall* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	switch (spider->mStep) {
	case 0: {
		spider->mSpiderStatus.mFlags |= INVULNERABLE;
		PlayAnimation(spider, ANIM_IDLE, 0.0f);
		spider->mTransferScale = 0.0f;
		ApplyScale(spider);
		const Vec playerPosition = game.mPlayer->mMoveTranslate;
		const f32 modelY         = HSD_JObjGetTranslationY(spider->mJObj);
		if (!(playerPosition.y < modelY - 20.0f || playerPosition.y > modelY + 20.0f) && InsideWalkArea(spider, playerPosition)
		    && game._5D080 == NULL) {
			StartTransferEffect(spider);
			++spider->mStep;
		}
		break;
	}
	case 1:
		StepTransferScale(spider, frames, false);
		break;
	case 2:
		if (IsTransferEnding(spider, frames)) {
			spider->mSpiderStatus.mFlags &= ~INVULNERABLE;
			spider->SetState(PATROL);
			spider->mSpiderStatus.mFlags |= EMERGED;
			lbl_8037E97C[game.mStage][spider->_AB4].mFlags |= EMERGED;
			spider->mPlayerGraceTimer = PlayerGraceUpdates(frames);
			if (game.mStage != 3 && game.mStage != 7 && game.mStage != 9 && rand() % 4 == 0)
				spider->mSpiderStatus.mFlags |= ALLOW_CHASE_TRANSFER;
		}
		break;
	}
}

/**
 * @note Address: 0x800F9AA0
 * @note Size: 0xA10
 */
extern "C" void fn_800F9AA0(XObjSpiderSmall* spider, u32 frames)
{
	XObjChr* player          = lbl_8025C400.mPlayer;
	const Vec playerPosition = player->mMoveTranslate;
	const f32 playerHeading  = player->mMoveRotate.y;

	switch (spider->mStep) {
	case 0:
		PlayAnimation(spider, ANIM_IDLE);
		if (fn_800F8520(&playerPosition, &spider->mMoveTranslate) >= 30.0f) {
			spider->mSpeed = 0.0f;
			spider->mTimer = 1;
			++spider->mStep;
		}
		break;
	case 1:
		if (--spider->mTimer < 0) {
			spider->mTransferScale = 1.0f;
			ApplyScale(spider);
			StartTransferEffect(spider);
			++spider->mStep;
		}
		break;
	case 2:
		StepTransferScale(spider, frames, true);
		break;
	case 3:
		if (IsTransferEnding(spider, frames)) {
			spider->mTimer = rand() % 30 + 30;
			++spider->mStep;
		}
		break;
	case 4:
		if (--spider->mTimer < 0) {
			const f32 radius         = 10.0f + fn_800A0414(player);
			spider->mGripAngleOffset = DEG2RAD * (rand() % 360);
			SetPositionAround(spider->mMoveTranslate, playerPosition, playerHeading + spider->mGripAngleOffset, radius, playerPosition.y);
			spider->mHeading = DirectionTo(spider->mMoveTranslate, playerPosition);
			StartTransferEffect(spider);
			++spider->mStep;
		}
		break;
	case 5:
		StepTransferScale(spider, frames, false);
		break;
		// Retail leaves the spider at its destination after fading back in.
	}
}

namespace {
inline void WalkNearHome(XObjSpiderSmall* spider, PatrolStep step)
{
	spider->mSteeringTarget.x = (12.0f + spider->mHome.x) - (rand() % 2400) / 100.0f;
	spider->mSteeringTarget.y = spider->mHome.y;
	spider->mSteeringTarget.z = (12.0f + spider->mHome.z) - (rand() % 2400) / 100.0f;
	spider->mStep             = step;
	spider->mSpeed            = 0.3f;
	PlayAnimation(spider, ANIM_WALK);
}

inline void WaitOnGround(XObjSpiderSmall* spider)
{
	PlayAnimation(spider, ANIM_IDLE);
	spider->mTimer = rand() % 30 + 30;
	spider->mStep  = WAIT;
}

inline void StartJump(XObjSpiderSmall* spider, f32 speed)
{
	spider->mSpeed = speed;
	if (spider->mSpeed < 0.08f)
		spider->mSpeed = 0.08f;
	else if (spider->mSpeed > 1.1f)
		spider->mSpeed = 1.1f;
	spider->mHeightStep = 4.0f;
	FaceTarget(spider);
	spider->mSpiderStatus.mFlags &= ~HIT;
}

inline void HopInPlace(XObjSpiderSmall* spider)
{
	PlayAnimation(spider, ANIM_JUMP_IN_PLACE);
	spider->mSpiderStatus.mFlags |= STEP_HEIGHT;
	spider->mSteeringTarget = spider->mMoveTranslate;
	StartJump(spider, 0.0f);
	spider->mStep = HOP;
}

inline void JumpAtPlayer(XObjSpiderSmall* spider, XObjChr* player, const Vec& playerPosition)
{
	const f32 radius = fn_800A0414(player);
	PlayAnimation(spider, ANIM_JUMP);
	spider->mSpiderStatus.mFlags |= STEP_HEIGHT;
	spider->mGripAngleOffset  = DEG2RAD * (rand() % 360);
	spider->mGripOffset.x     = radius * (f32)sin(spider->mGripAngleOffset);
	spider->mGripOffset.y     = (-rand() % 800) / 100;
	spider->mGripOffset.z     = radius * (f32)cos(spider->mGripAngleOffset);
	spider->mSteeringTarget.x = playerPosition.x + radius * (f32)sin(spider->mGripAngleOffset);
	spider->mSteeringTarget.y = playerPosition.y + (-rand() % 800) / 100;
	spider->mSteeringTarget.z = playerPosition.z + radius * (f32)cos(spider->mGripAngleOffset);
	StartJump(spider, fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) / 20.0f);
	spider->mStatus.mFlags |= AIRBORNE;
	spider->mStep = JUMP_TOWARD_PLAYER;
}

inline void StopAtAreaEdge(XObjSpiderSmall* spider)
{
	if (!InsideWalkArea(spider, spider->mMoveTranslate)) {
		spider->mSteeringTarget.x = spider->mMoveTranslate.x;
		spider->mSteeringTarget.z = spider->mMoveTranslate.z;
		spider->mSpeed            = 0.0f;
	}
}

inline bool GrabPlayerInRange(XObjSpiderSmall* spider, XObjChr* player, const Vec& playerPosition)
{
	const f32 distance = fn_800F8520(&playerPosition, &spider->mMoveTranslate);
	if (distance < (12.0f + fn_800A0414(player)) - 1.5f)
		spider->mStatus.mFlags |= AIRBORNE;
	if (!(distance < (8.0f + fn_800A0414(player)) - 1.5f))
		return false;

	spider->mStatus.mFlags |= AIRBORNE;
	spider->mSpeed           = 0.0f;
	spider->mHeightStep      = 0.0f;
	spider->mMoveTranslate.y = 10.0f + spider->mGripOffset.y;
	spider->mShakeStrength   = 1.0f;
	spider->mGripStrength    = 40.0f;
	spider->mStep            = HOLD_PLAYER;
	spider->mSpiderStatus.mFlags |= GRABBING_PLAYER;
	++lbl_8065B2D8;
	player->_A40 = 0.4f;
	PlayAnimation(spider, ANIM_GRAB);
	return true;
}

inline void UpdateGrip(XObjSpiderSmall* spider, CGame& game, const Vec& playerPosition, f32 playerHeading, bool shaking)
{
	spider->_AA8     = 0;
	const f32 radius = fn_800A0414(game.mPlayer);
	const f32 angle  = playerHeading + spider->mGripAngleOffset;
	SetPositionAround(spider->mMoveTranslate, playerPosition, angle, radius, 10.0f + playerPosition.y + spider->mGripOffset.y);
	spider->mHeading = DirectionTo(spider->mMoveTranslate, playerPosition);

	if (shaking) {
		spider->mGripStrength -= spider->mShakeStrength;
		spider->mShakeStrength = 8.0f;
	}
	if (spider->mShakeStrength > 1.0f)
		spider->mShakeStrength -= 1.0f;

	if (game._5D080 != NULL) {
		SetPositionAround(spider->mSteeringTarget, playerPosition, angle, radius, playerPosition.y);
		fn_800F54B4(spider);
		PlayAnimation(spider, ANIM_DROP);
		spider->mSpeed = 0.0f;
		spider->mStatus.mFlags |= AIRBORNE;
		spider->mStep = DROP_DURING_EVENT;
	} else if (Abs(playerPosition.y - spider->mHome.y) > 10.0f) {
		fn_800F54B4(spider);
		spider->mSpiderStatus.mFlags |= RETURN_HOME;
		spider->SetState(RETREAT);
	} else if (spider->mGripStrength <= 0.0f || fn_800D4B60(&game.mPlayer->mLift)) {
		const f32 dropDistance = (20.0f + radius) + (rand() % 3000) / 100.0f;
		const f32 dropHeading  = 3.1415927f + DirectionTo(spider->mMoveTranslate, playerPosition);
		SetPositionAround(spider->mSteeringTarget, playerPosition, dropHeading, dropDistance, playerPosition.y);
		fn_800F54B4(spider);
		PlayAnimation(spider, ANIM_DROP);
		spider->mSpeed = 1.0f;
		spider->mStatus.mFlags |= AIRBORNE;
		if (radius >= 2.0f)
			spider->_AA8 = 1;
		++spider->mStep;
	}
}
} // namespace

/**
 * @note Address: 0x800FA4B0
 * @note Size: 0x2480
 */
extern "C" void fn_800FA4B0(XObjSpiderSmall* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	CPad pad(0);
	const Vec playerPosition = game.mPlayer->mMoveTranslate;
	const f32 playerHeading  = game.mPlayer->mMoveRotate.y;
	if (fn_800F57C0(spider))
		spider->mPlayerGraceTimer = PlayerGraceUpdates(frames);
	else if (--spider->mPlayerGraceTimer < 0)
		spider->mPlayerGraceTimer = 0;

	const s32 step = spider->mStep;
	const bool attacking
	    = step == PREPARE_ATTACK || step == JUMP_TOWARD_PLAYER || step == FALL_TOWARD_PLAYER || step == HOP || step == FALL_FROM_HOP;
	spider->mFloors = lbl_8065A798[attacking ? 1 : 0];
	spider->_250[1] = 0;
	spider->_250[0] = 0;

	switch (step) {
	case WAIT:
		spider->mTurnSpeed = 0.0f;
		if (--spider->mTimer <= 0) {
			WalkNearHome(spider, WANDER);
			spider->mTimer = rand() % 30 + 10;
		} else if (fn_800F8520(&playerPosition, &spider->mMoveTranslate) < 64.0f && fn_800F5690(spider)) {
			spider->mSteeringTarget = playerPosition;
			PlayAnimation(spider, ANIM_WALK);
			++spider->mStep;
		}
		break;
	case WANDER:
		FaceTarget(spider);
		if (fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 2.0f) {
			spider->mStep  = WAIT;
			spider->mSpeed = 0.0f;
			spider->mTimer = rand() % 30 + 30;
			PlayAnimation(spider, ANIM_IDLE);
			break;
		}
		if (--spider->mTimer < 0) {
			spider->mSpeed = 0.0f;
			PlayAnimation(spider, ANIM_PREPARE_JUMP);
			spider->mStep = PREPARE_WANDER_HOP;
		}
		if (!InsideWalkArea(spider, spider->mMoveTranslate))
			spider->mSteeringTarget = spider->mHome;
		if (spider->mPlayerGraceTimer <= 0) {
			if (!spider->mSpiderStatus.Check(ALLOW_CHASE_TRANSFER) || game.mTimeState.mDuration == 0.0f) {
				spider->SetState(RETREAT);
			} else {
				spider->mTransferAttempts = rand() % 4 + 3;
				spider->SetState(CHASE_TRANSFER);
			}
		}
		break;
	case PREPARE_WANDER_HOP:
		if (IsAnimationEnding(spider, frames))
			HopInPlace(spider);
		break;
	case HOP:
		if (fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 2.0f)
			++spider->mStep;
		else
			AccelerateFall(spider, frames);
		break;
	case FALL_FROM_HOP:
		AccelerateFall(spider, frames);
		if (spider->mMoveTranslate.y <= spider->mHome.y + (f32)frames)
			LandAtHomeHeight(spider);
		break;
	case WAIT_FOR_HOP_LANDING:
	case WAIT_FOR_LANDING:
		if (IsAnimationEnding(spider, frames))
			WaitOnGround(spider);
		break;
	case DROP_DURING_EVENT:
		spider->mHeightStep -= 0.08f;
		if (spider->mMoveTranslate.y <= spider->mHome.y) {
			spider->mHeightStep      = 0.0f;
			spider->mMoveTranslate.y = spider->mHome.y;
			PlayAnimation(spider, ANIM_LAND);
			spider->mStep = WAIT_FOR_EVENT_LANDING;
		}
		break;
	case WAIT_FOR_EVENT_LANDING:
		if (IsAnimationEnding(spider, frames))
			WalkNearHome(spider, RETREAT_DURING_EVENT);
		break;
	case RETREAT_DURING_EVENT:
		FaceTarget(spider);
		if (fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 2.0f) {
			spider->mStep  = WAIT_FOR_EVENT_END;
			spider->mSpeed = 0.0f;
			spider->mTimer = rand() % 30 + 30;
			PlayAnimation(spider, ANIM_IDLE);
		} else if (game._5D080 == NULL) {
			spider->mStep = WAIT;
		}
		break;
	case WAIT_FOR_EVENT_END:
		if (game._5D080 == NULL)
			spider->mStep = WAIT;
		break;
	case APPROACH:
		spider->mSpeed          = 0.3f;
		spider->mSteeringTarget = playerPosition;
		FaceTarget(spider);
		if (fn_800F8520(&spider->mSteeringTarget, &spider->mMoveTranslate) < 20.0f) {
			spider->mSpeed = 0.0f;
			PlayAnimation(spider, ANIM_PREPARE_JUMP);
			spider->mTimer = GetSmallSpiderGripDuration();
			++spider->mStep;
		}
		if (!fn_800F5690(spider))
			WalkNearHome(spider, WANDER);
		if (!InsideWalkArea(spider, spider->mMoveTranslate))
			WalkNearHome(spider, WANDER);
		break;
	case PREPARE_ATTACK:
		if (IsAnimationEnding(spider, frames) && --spider->mTimer < 0) {
			spider->mSteeringTarget = playerPosition;
			if (fn_800F8520(&spider->mSteeringTarget, &spider->mMoveTranslate) >= 20.0f)
				HopInPlace(spider);
			else
				JumpAtPlayer(spider, game.mPlayer, playerPosition);
		}
		break;
	case HOLD_PLAYER:
		UpdateGrip(spider, game, playerPosition, playerHeading, (pad.mPad->mTrigger & SHAKE_DIRECTIONS) != 0);
		break;
	case DROP_FROM_PLAYER: {
		spider->mHeightStep -= 0.08f * (f32)frames;
		const bool landed = spider->mMoveTranslate.y <= spider->mHome.y + (f32)frames;
		if (landed) {
			spider->mHeightStep      = 0.0f;
			spider->mMoveTranslate.y = spider->mHome.y;
		}
		StopAtAreaEdge(spider);
		FaceTarget(spider);
		if (fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 0.5f * (f32)frames) {
			spider->mSpeed = 0.0f;
			if (landed) {
				PlayAnimation(spider, ANIM_LAND);
				++spider->mStep;
			}
		}
		break;
	}
	case RECOVER_FROM_DROP:
		if (++spider->mTimer % 30 < 15) {
			spider->vf12C(1, 0, 128, 0, 0.0f);
			spider->vf12C(1, 128, 0, 0, 0.0f);
		} else {
			spider->vf12C(1, 0, 0, 0, 0.0f);
		}
		if (IsAnimationEnding(spider, frames)) {
			spider->vf12C(1, 0, 0, 0, 0.0f);
			spider->mTimer = 0;
			if (--spider->mHitPoints <= 0)
				spider->mHitPoints = 0;
			spider->mSpiderStatus.mFlags &= ~INVULNERABLE;
			if (spider->mHitPoints == 0) {
				spider->SetState(XObjSpiderSmall::STATE_DEFEAT);
			} else {
				spider->mStep = WAIT;
				spider->mSpiderStatus.mFlags &= ~STEP_HEIGHT;
				PlayAnimation(spider, ANIM_IDLE);
				spider->mTimer = rand() % 30 + 30;
			}
		}
		break;
	case JUMP_TOWARD_PLAYER:
		if (!GrabPlayerInRange(spider, game.mPlayer, playerPosition)) {
			StopAtAreaEdge(spider);
			if (fn_800F841C(&spider->mSteeringTarget, &spider->mMoveTranslate) < 2.0f) {
				PlayAnimation(spider, ANIM_DROP);
				++spider->mStep;
			} else {
				AccelerateFall(spider, frames);
			}
		}
		break;
	case FALL_TOWARD_PLAYER:
		if (!GrabPlayerInRange(spider, game.mPlayer, playerPosition)) {
			AccelerateFall(spider, frames);
			if (!InsideWalkArea(spider, spider->mMoveTranslate))
				spider->mSpeed = 0.0f;
			if (spider->mMoveTranslate.y <= spider->mHome.y + (f32)frames)
				LandAtHomeHeight(spider);
		}
		break;
	}
}
