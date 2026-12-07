#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/cscrn.h"
#include "game/gmath.h"
#include "game/xchr.h"
#include <stdlib.h>

extern "C" {
void fn_80068C8C(f32* value, f32* target, f32 step);
u8 fn_800A0000(XObjChr* chr);
f32 fn_800A2CE4(CJObj* object);
f32 fn_800A2D88(CJObj* object);
void fn_800EB928(XObjSpider* spider);
s32 fn_800EBA30(XObjSpider* spider);
BOOL fn_800EBBF0(XObjSpider* spider);
bool IsSpiderInsideMovementArea(XObjSpider* spider);
f32 fn_800EF854(const Vec* first, const Vec* second);
void LaunchSpiderShot(XObjSpider* spider);
}

namespace {
enum EncounterPhase {
	WAIT_FOR_PLAYER         = 0,
	TURN_TOWARD_PLAYER      = 1,
	RAISE_GUARD             = 2,
	SELECT_ATTACK           = 3,
	LOWER_GUARD             = 4,
	PREPARE_CHARGE          = 5,
	CHARGE                  = 6,
	END_CHARGE              = 7,
	FINISH_MOVING_TO_TARGET = 8,
	TURN_LEFT               = 10,
	TURN_RIGHT              = 11,
	WAIT_FOR_REACH_FRAME    = 20,
	WAIT_FOR_REACH_END      = 21,
	STOP_FOR_BLOCKER        = 30,
	FACE_BLOCKER            = 31,
	BACK_AWAY               = 32,
	WAIT_FOR_CLEARANCE      = 33,
	START_APPROACH          = 40,
	APPROACH                = 41,
};

const u32 HAS_MOVEMENT_AREA  = 0x400;
const u32 CHARGE_CONTACT     = 0x1000;
const u64 SUPPRESS_QUAKE     = 0x100;
const s32 RETREAT_STATE      = 7;
const s32 REACH_START_SOUND  = 0x1A0;
const s32 REACH_LOOP_SOUND   = 0x12A;
const f32 DETECT_DISTANCE    = 120.0f;
const f32 GUARD_DISTANCE     = 68.0f;
const f32 CHARGE_DISTANCE    = 48.0f;
const f32 BACK_AWAY_DISTANCE = 48.0f;
const f32 NORMAL_TURN_SPEED  = 0.1f;
const f32 TURN_STEP          = 0.10471976f;

inline void PlayAnimation(XObjSpider* spider, s32 id, BOOL force = FALSE, f32 rate = 1.0f)
{
	spider->SetAnim(id, force, NULL, NULL, NULL, 0.0f, rate, 0.0f, 10.0f);
}

inline bool AnimationEnding(XObjSpider* spider, u32 frames)
{
	const f32 current = fn_800A2D88(spider);
	const f32 end     = fn_800A2CE4(spider);
	return end - (f32)frames <= current;
}

inline bool WalkingSoundDue(const XObjSpider* spider, f32 current, f32 marker)
{
#if defined(VERSION_PAL)
	return marker <= current && (spider->mAnimStartFrame <= marker || spider->mAnimStartFrame > current);
#else
	return current == marker;
#endif
}

inline void UpdateWalkingSound(XObjSpider* spider)
{
	const f32 current = fn_800A2D88(spider);
	if (WalkingSoundDue(spider, current, 1.0f) || WalkingSoundDue(spider, current, 15.0f)) {
		fn_800EB928(spider);
	}
}

inline bool ReachLaunchDue(XObjSpider* spider)
{
	const f32 current = fn_800A2D88(spider);
#if defined(VERSION_PAL)
	return 30.0f <= current && (spider->mAnimStartFrame < 30.0f || spider->mAnimStartFrame > current);
#else
	return current == 30.0f || current == 31.0f || current == 32.0f;
#endif
}

inline f32 HeadingTo(const XObjSpider* spider, const Vec& target)
{
	return (f32)atan2(target.x - spider->mMoveTranslate.x, target.z - spider->mMoveTranslate.z);
}

inline void PickBackingDestination(XObjSpider* spider)
{
	const f32 reverse       = PI + spider->mHeading;
	spider->mTravelTarget.x = BACK_AWAY_DISTANCE * (f32)sin(reverse) + spider->mMoveTranslate.x;
	spider->mTravelTarget.y = spider->mMoveTranslate.y;
	spider->mTravelTarget.z = BACK_AWAY_DISTANCE * (f32)cos(reverse) + spider->mMoveTranslate.z;
}

inline void BackAway(XObjSpider* spider)
{
	spider->mHeading = PI + HeadingTo(spider, spider->mTravelTarget);
	spider->mSpeed   = -0.5f;
}

inline bool AttackVisible(XObjSpider* spider)
{
	f32 radius = spider->vf110() * 0.5f;
	if (radius < 1.0f) {
		radius = 1.0f;
	}
	f32 height = spider->vf114();
	if (height < 1.0f) {
		height = 1.0f;
	}
	f32 widthOnScreen, heightOnScreen;
	return spider->vf118(&widthOnScreen, &heightOnScreen, NULL, radius, height) != FALSE;
}

inline void StopCharge(XObjSpider* spider)
{
	PlayAnimation(spider, 12);
	spider->mSpeed = 0.0f;
	spider->mFlags.mFlags &= ~CHARGE_CONTACT;
}

inline void CheckForBlocker(XObjSpider* spider)
{
	const s32 blocker = fn_800EBA30(spider);
	if (blocker != -1) {
		spider->mBlockingSpiderIndex = blocker;
		spider->mPhase               = STOP_FOR_BLOCKER;
	}
}
} // namespace

/**
 * @note Address: 0x800EE050
 * @note Size: 0x1804 (US)
 */
extern "C" void fn_800EE050(XObjSpider* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	const CVec playerPos(game.mPlayer->mMoveTranslate);
	const f32 playerDistance = fn_800EF854(&playerPos, &spider->mMoveTranslate);

	if (game._5D080 != NULL || (spider->mFlags.Check(HAS_MOVEMENT_AREA) && !IsSpiderInsideMovementArea(spider))) {
		spider->SetState(RETREAT_STATE);
		return;
	}

	switch (spider->mPhase) {
	case WAIT_FOR_PLAYER:
		PlayAnimation(spider, 1);
		spider->mSpeed = 0.0f;
		if (playerDistance <= DETECT_DISTANCE) {
			spider->mTargetHeading = spider->mHeading;
			spider->mCounter       = (rand() % 30 + 30) / frames;
			++spider->mPhase;
			spider->_98C = spider->mTargetHeading;
		}
		break;
	case TURN_TOWARD_PLAYER: {
		if (--spider->mCounter < 0) {
			spider->mPhase = START_APPROACH;
			break;
		}

		spider->mHeading     = HeadingTo(spider, playerPos);
		const f32 difference = spider->mTargetHeading - spider->mHeading;
		if (difference > PI) {
			spider->mHeading += TWO_PI;
		} else if (difference < -PI) {
			spider->mHeading -= TWO_PI;
		}
		fn_80068C8C(&spider->mTargetHeading, &spider->mHeading, 0.018f);

		if (spider->mHeading > spider->mTargetHeading) {
			PlayAnimation(spider, 6, AnimationEnding(spider, frames));
		} else if (spider->mHeading < spider->mTargetHeading) {
			PlayAnimation(spider, 7, AnimationEnding(spider, frames));
		} else {
			PlayAnimation(spider, 15);
		}

		if (playerDistance <= GUARD_DISTANCE) {
			spider->mTurnSpeed = 0.0f;
			PlayAnimation(spider, 9);
			spider->mTurnSpeed = NORMAL_TURN_SPEED;
			spider->mPhase     = RAISE_GUARD;
		} else if (playerDistance > DETECT_DISTANCE) {
			spider->mTurnSpeed = NORMAL_TURN_SPEED;
			spider->mPhase     = WAIT_FOR_PLAYER;
		}
		break;
	}
	case RAISE_GUARD:
		if (AnimationEnding(spider, frames)) {
			PlayAnimation(spider, 10);
			spider->mCounter = rand() % 5 + 5;
			++spider->mPhase;
		}
		break;
	case SELECT_ATTACK: {
		spider->mHeading = HeadingTo(spider, playerPos);
		const f32 turn   = spider->mHeading - spider->mTargetHeading;
		if (AnimationEnding(spider, frames)) {
			if (turn < 0.0f) {
				PlayAnimation(spider, 14, TRUE);
			} else if (turn > 0.0f) {
				PlayAnimation(spider, 13, TRUE);
			} else {
				PlayAnimation(spider, 10);
			}
		}
		spider->mTargetHeading = spider->mHeading;
		if (--spider->mCounter < 0 && AttackVisible(spider)) {
			PlayAnimation(spider, 24);
			fn_8001E904((CSound*)&game.mSound, REACH_START_SOUND, 255);
			spider->mPhase = WAIT_FOR_REACH_FRAME;
			break;
		}
		if (playerDistance <= CHARGE_DISTANCE && AttackVisible(spider)) {
			PlayAnimation(spider, 26);
			spider->mTravelTarget = playerPos;
			spider->mHeading      = HeadingTo(spider, spider->mTravelTarget);
			spider->mPhase        = PREPARE_CHARGE;
		}
		break;
	}
	case LOWER_GUARD:
		spider->mHeading = HeadingTo(spider, playerPos);
		spider->mSpeed   = 0.0f;
		if (AnimationEnding(spider, frames)) {
			PlayAnimation(spider, 1);
			spider->mTargetHeading = spider->mHeading;
			spider->mPhase         = TURN_TOWARD_PLAYER;
		}
		break;
	case PREPARE_CHARGE:
		if (AnimationEnding(spider, frames)) {
			spider->mTravelTarget = playerPos;
			spider->mHeading      = HeadingTo(spider, spider->mTravelTarget);
			PlayAnimation(spider, 11, FALSE, 2.0f);
			spider->mSpeed   = 1.25f;
			spider->mCounter = 24 * frames;
			spider->mFlags.mFlags |= CHARGE_CONTACT;
			spider->mPhase = CHARGE;
		}
		break;
	case CHARGE:
		if (fn_800EF854(&playerPos, &spider->mMoveTranslate) < 20.0f && fn_800A0000(game.mPlayer) == 0
		    && spider->mFlags.Check(CHARGE_CONTACT)) {
			f32 height = playerPos.y - spider->mMoveTranslate.y;
			if (height < 0.0f) {
				height = -height;
			}
			if (height < 8.0f) {
				game.mPlayer->vf138(playerPos, 10.0f);
				if (!(game.mStatus.mFlags & SUPPRESS_QUAKE)) {
					fn_800242A8((CScrnQuake*)game.mQuake, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f);
				}
				StopCharge(spider);
				spider->mRumbleState = 1;
				spider->mPhase       = END_CHARGE;
				break;
			}
		}
		UpdateWalkingSound(spider);
		if (--spider->mCounter < 0) {
			StopCharge(spider);
			spider->mPhase = END_CHARGE;
		} else {
			CheckForBlocker(spider);
		}
		break;
	case END_CHARGE:
		if (AnimationEnding(spider, frames)) {
			spider->mHome      = spider->mMoveTranslate;
			spider->mTurnSpeed = NORMAL_TURN_SPEED;
			spider->mPhase     = WAIT_FOR_PLAYER;
		}
		break;
	case FINISH_MOVING_TO_TARGET:
		UpdateWalkingSound(spider);
		if (fn_800EF854(&spider->mTravelTarget, &spider->mMoveTranslate) <= 1.0f) {
			spider->mSpeed = 0.0f;
			if (AnimationEnding(spider, frames)) {
				PlayAnimation(spider, 1);
				spider->mCounter = 0;
				spider->mPhase   = WAIT_FOR_PLAYER;
			}
		}
		break;
	case TURN_LEFT:
	case TURN_RIGHT:
		spider->mHeading += spider->mPhase == TURN_LEFT ? -TURN_STEP : TURN_STEP;
		if (AnimationEnding(spider, frames)) {
			spider->mHeading = spider->mTurnReturnHeading;
			PlayAnimation(spider, 15);
			spider->mTargetHeading = spider->mHeading;
			spider->mTurnSpeed     = NORMAL_TURN_SPEED;
			spider->mPhase         = TURN_TOWARD_PLAYER;
		}
		break;
	case WAIT_FOR_REACH_FRAME:
		if (ReachLaunchDue(spider)) {
			LaunchSpiderShot(spider);
			++spider->mPhase;
		}
		break;
	case WAIT_FOR_REACH_END:
		if (!spider->mCarry.mFlags.Check(CarryInfo::DRAW_MODEL)) {
			fn_8001E660((CSound*)&game.mSound, REACH_LOOP_SOUND);
			spider->mCounter = rand() % 30 + 30;
			if (AnimationEnding(spider, frames)) {
				PlayAnimation(spider, 10);
			}
			PlayAnimation(spider, 12);
			spider->mPhase = LOWER_GUARD;
		}
		break;
	case STOP_FOR_BLOCKER:
		PlayAnimation(spider, 12);
		spider->mSpeed = 0.0f;
		++spider->mPhase;
		break;
	case FACE_BLOCKER:
		if (AnimationEnding(spider, frames)) {
			PlayAnimation(spider, 8);
			const XObjPool& pool      = game.mPools[14];
			const XObjSpider* blocker = (const XObjSpider*)(pool.mObjects + spider->mBlockingSpiderIndex * pool.mStride);
			spider->mHeading          = HeadingTo(spider, blocker->mMoveTranslate);
			PickBackingDestination(spider);
			spider->mCounter = 24 / frames;
			BackAway(spider);
			++spider->mPhase;
		}
		break;
	case BACK_AWAY:
		UpdateWalkingSound(spider);
		if ((fn_800EF854(&spider->mTravelTarget, &spider->mMoveTranslate) <= 2.0f || --spider->mCounter < 0) && !fn_800EBBF0(spider)) {
			spider->mSpeed = 0.0f;
			if (AnimationEnding(spider, frames)) {
				PlayAnimation(spider, 1);
				spider->mPhase = WAIT_FOR_PLAYER;
			}
		}
		break;
	case WAIT_FOR_CLEARANCE:
		if (!fn_800EBBF0(spider) || --spider->mCounter < 0) {
			PlayAnimation(spider, 8);
			PickBackingDestination(spider);
			spider->mCounter = 24 * frames;
			BackAway(spider);
			spider->mPhase = BACK_AWAY;
		}
		break;
	case START_APPROACH:
		PlayAnimation(spider, 2, FALSE, 2.0f);
		spider->mTravelTarget = playerPos;
		spider->mHeading      = HeadingTo(spider, spider->mTravelTarget);
		spider->mCounter      = (rand() % 32 + 32) / frames;
		spider->mSpeed        = 1.0f;
		++spider->mPhase;
		break;
	case APPROACH: {
		UpdateWalkingSound(spider);
		const f32 distance = fn_800EF854(&spider->mTravelTarget, &spider->mMoveTranslate);
		if (distance <= GUARD_DISTANCE) {
			spider->mSpeed = 0.0f;
			PlayAnimation(spider, 9);
			spider->mTurnSpeed = NORMAL_TURN_SPEED;
			spider->mPhase     = RAISE_GUARD;
			break;
		}
		// The guard radius already covers the retail 2-unit arrival check.
		if (--spider->mCounter < 0) {
			spider->mSpeed = 0.0f;
			if (AnimationEnding(spider, frames)) {
				PlayAnimation(spider, 1);
				spider->mPhase = WAIT_FOR_PLAYER;
				break;
			}
		}
		CheckForBlocker(spider);
		break;
	}
	}
}
