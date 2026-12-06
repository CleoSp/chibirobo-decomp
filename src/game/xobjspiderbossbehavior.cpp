#include "game/xobjspiderboss.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/cscrn.h"
#include "game/gmath.h"
#include "game/infoscrn.h"
#include "game/xchr.h"
#include "game/video.h"

#include <stdlib.h>

extern "C" {
#include <sysdolphin/controller.h>
}

extern "C" {
void fn_80068C8C(f32* current, f32* target, f32 step);
void fn_8010D390(s32 mode);
void fn_8010C0F0(s32 animation);
void fn_8010BF80();
u8 fn_800D4B60(XActLift* action);
extern f32 lbl_8065B2EC;
}

namespace {
enum PatrolStep {
	CHOOSE_PATROL_POINT,
	TURN_TOWARD_PATROL_POINT,
	WAIT_TO_WALK,
	WALK_TO_PATROL_POINT,
	AIM_TOWARD_PLAYER,
	TURN_TOWARD_PLAYER,
	START_PATROL_ATTACK,
	FINISH_PATROL_ATTACK,
	WAIT_FOR_HUD = 30,
};
enum PatrolAnimation {
	PATROL_IDLE = 23,
	PATROL_WALK,
	PATROL_TURN_LEFT,
	PATROL_TURN_RIGHT,
	PATROL_ATTACK,
};

const s32 WALK_DUST    = 0xB6;
const u64 GAME_RUNNING = 1;
const u64 GAME_STOPPED = 0x22;

inline bool GameAcceptsMovementInput(const CGame& game)
{
	return (game.mStatus.mFlags & GAME_RUNNING) && !(game.mStatus.mFlags & GAME_STOPPED)
	    && ((game.mDvdStatus == 0 && game.mPrevDvdStatus == 0) || game.mDiskOk);
}

inline f32 HeadingTo(const Vec& origin, const Vec& destination)
{
	return atan2(destination.x - origin.x, destination.z - origin.z);
}

inline void TurnTowardHeading(XObjSpiderBoss* spider, f32 step)
{
	const f32 delta = spider->mTargetRotY - spider->mHeading;
	if (delta > PI)
		spider->mHeading += TWO_PI;
	else if (delta < -PI)
		spider->mHeading -= TWO_PI;
	fn_80068C8C(&spider->mTargetRotY, &spider->mHeading, step);
}

inline void SetPatrolAnimation(XObjSpiderBoss* spider, s32 anim)
{
	HSD_AnimJoint* joints       = spider->vfF0(anim);
	HSD_MatAnimJoint* materials = spider->vfF4(PATROL_IDLE);
	HSD_ShapeAnimJoint* shapes  = spider->vfF8(anim);
	spider->SetAnim(0, TRUE, joints, materials, shapes, 0.0f, 1.0f, 1.0f, 10.0f);
	spider->mAltAnimId = anim;
}

inline void BeginPatrolTurn(XObjSpiderBoss* spider, const Vec& target, s32 turningStep, s32 alignedStep)
{
	spider->mHeading = HeadingTo(spider->mMoveTranslate, target);
	f32 delta        = spider->mHeading - spider->mTargetRotY;
	if (delta < 0.0f)
		delta += TWO_PI;

	if (delta < PI) {
		SetPatrolAnimation(spider, PATROL_TURN_RIGHT);
		spider->mStep = turningStep;
	} else if (delta > PI) {
		SetPatrolAnimation(spider, PATROL_TURN_LEFT);
		spider->mStep = turningStep;
	} else {
		SetPatrolAnimation(spider, PATROL_IDLE);
		spider->mStep = alignedStep;
	}
}

inline bool IsAnimationFinishing(XObjSpiderBoss* spider, u32 frames)
{
	HSD_AObj* anim    = GetAObj(spider->mJObj);
	const f32 end     = anim != NULL ? HSD_AObjGetEndFrame(anim) : 0.0f;
	anim              = GetAObj(spider->mJObj);
	const f32 current = anim != NULL ? HSD_AObjGetCurrentFrame(anim) : 0.0f;
	return end - (f32)frames <= current;
}

inline void StartPatrolDust(XObjSpiderBoss* spider, CParticle* particle, bool restart)
{
	const SpiderBossEncounterData& data = lbl_8020AFC0;
	const Vec& scale                    = restart ? data.mDustRepeatScale : data.mDustInitialScale;
	Vec angles                          = restart ? data.mDustRepeatAngles : data.mDustInitialAngles;
	angles.y                            = spider->mTargetRotY;
	particle->CreateSRT(WALK_DUST, 1, spider->mMoveTranslate, scale, angles, TRUE);
	spider->mPatrolDustActive = TRUE;
}
} // namespace

/**
 * @note Address: 0x80100430
 * @note Size: 0x11FC (US)
 */
extern "C" void fn_80100430(XObjSpiderBoss* spider, u32 frames)
{
	CGame& game         = lbl_8025C400;
	const Vec playerPos = game.mPlayer->mMoveTranslate;
	InfoScrn* info      = (InfoScrn*)game.mInfoScrn;
	CParticle* particle = (CParticle*)game.mParticle;
	if (fn_800665E0(info) && spider->mStep != WAIT_FOR_HUD) {
		SetPatrolAnimation(spider, PATROL_IDLE);
		spider->mSpeed = 0.0f;
		spider->mStep  = WAIT_FOR_HUD;
	}

	switch (spider->mStep) {
	case CHOOSE_PATROL_POINT: {
		spider->mTimer = (rand() % 30 + 30) / frames;
		spider->mSpeed = 0.0f;
		SetPatrolAnimation(spider, PATROL_IDLE);
		spider->mSpiderStatus.mFlags |= XObjSpiderBoss::CONTACT_ATTACK;
		const u32 selected = rand() % (ARRAY_SIZE(lbl_8020AFC0.mPatrolPositions) - 1);
		const u32 point    = selected + (selected >= spider->mLastPatrolSelection);
		// The retail index is in the list with the previous index removed.
		spider->mLastPatrolSelection = selected;
		spider->mPatrolTarget        = lbl_8020AFC0.mPatrolPositions[point];
		BeginPatrolTurn(spider, spider->mPatrolTarget, TURN_TOWARD_PATROL_POINT, WAIT_TO_WALK);
		break;
	}
	case TURN_TOWARD_PATROL_POINT:
		TurnTowardHeading(spider, 0.12f);
		if (spider->mTargetRotY == spider->mHeading) {
			SetPatrolAnimation(spider, PATROL_IDLE);
			spider->mStep = WAIT_TO_WALK;
		}
		break;
	case WAIT_TO_WALK:
		if (--spider->mTimer < 0) {
			spider->mSpeed = 1.0f;
			SetPatrolAnimation(spider, PATROL_WALK);
			StartPatrolDust(spider, particle, false);
			spider->mTimer = rand() % 30 + 30;
			spider->mStep  = WALK_TO_PATROL_POINT;
		}
		break;
	case WALK_TO_PATROL_POINT: {
		if (spider->mAltAnimId == PATROL_WALK) {
			if (!spider->mPatrolDustActive)
				StartPatrolDust(spider, particle, true);
			if (IsAnimationFinishing(spider, frames)) {
				spider->mPatrolDustActive = FALSE;
				particle->Kill(WALK_DUST);
			}
		}
		const Vec& target   = spider->mPatrolTarget;
		const Vec& position = spider->mMoveTranslate;
		spider->mHeading    = HeadingTo(position, target);
		spider->mTargetRotY = spider->mHeading;
		const f32 dx        = target.x - position.x;
		const f32 dy        = target.y - position.y;
		const f32 dz        = target.z - position.z;
		if (sqrtf(dy * dy + dx * dx + dz * dz) < 2.0f) {
			spider->mPatrolDustActive = FALSE;
			particle->Kill(WALK_DUST);
			SetPatrolAnimation(spider, PATROL_IDLE);
			spider->mSpeed       = 0.0f;
			spider->mAttackTimer = 5;
			spider->mStep        = AIM_TOWARD_PLAYER;
		}
		break;
	}
	case AIM_TOWARD_PLAYER:
		BeginPatrolTurn(spider, playerPos, TURN_TOWARD_PLAYER, START_PATROL_ATTACK);
		break;
	case TURN_TOWARD_PLAYER:
		TurnTowardHeading(spider, 0.12f);
		if (spider->mTargetRotY == spider->mHeading) {
			SetPatrolAnimation(spider, PATROL_IDLE);
			spider->mStep = START_PATROL_ATTACK;
		}
		break;
	case START_PATROL_ATTACK:
		if (--spider->mAttackTimer < 0) {
			spider->mStep = CHOOSE_PATROL_POINT;
		} else {
			SetPatrolAnimation(spider, PATROL_ATTACK);
			fn_8010D390(1);
			fn_8001E904((CSound*)&game.mSound, 0x16001B, 255);
			spider->mStep = FINISH_PATROL_ATTACK;
		}
		break;
	case FINISH_PATROL_ATTACK:
		if (IsAnimationFinishing(spider, frames))
			spider->mStep = AIM_TOWARD_PLAYER;
		break;
	case WAIT_FOR_HUD:
		if (!fn_800665E0(info) && GameAcceptsMovementInput(game) && game._5D080 == NULL)
			spider->mStep = CHOOSE_PATROL_POINT;
		break;
	}
}

namespace {
enum SuctionStep {
	START_TRACKING          = 0,
	TRACK_PLAYER            = 1,
	GRAB_WINDUP             = 10,
	WAIT_TO_PULL            = 11,
	PULL_TOWARD_JOINT       = 12,
	STRUGGLING              = 13,
	COOLDOWN                = 20,
	SUCTION_WAIT_FOR_HUD    = 30,
	START_SCRIPTED_TRACKING = 100,
	SCRIPTED_TRACKING       = 101,
};

const u32 STICK_DIRECTIONS        = HSD_PAD_STICK_UP | HSD_PAD_STICK_DOWN | HSD_PAD_STICK_LEFT | HSD_PAD_STICK_RIGHT;
const u64 SUPPRESS_QUAKE          = 0x100;
const u64 GRAB_OBJECT_FLAG        = 0x100000;
const f32 TURN_TOWARD_PLAYER_STEP = 0.018f;
const f32 TRACK_PLAYER_RANGE      = 220.0f;
const f32 GRAB_PLAYER_RANGE       = 70.0f;
const s32 SUCTION_SOUND           = 0x16001F;

inline f32 DistanceBetween(const Vec& a, const Vec& b)
{
	const f32 dx = a.x - b.x;
	const f32 dy = a.y - b.y;
	const f32 dz = a.z - b.z;
	return sqrtf(dy * dy + dx * dx + dz * dz);
}

inline void SetSuctionAnimation(XObj* object, s32 anim, BOOL force = FALSE)
{
	object->SetAnim(anim, force, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
}

inline void TurnWithAnimation(XObjSpiderBoss* spider, const Vec& destination, u32 frames, s32 idle, s32 positiveTurn, s32 negativeTurn)
{
	spider->mHeading = HeadingTo(spider->mMoveTranslate, destination);
	TurnTowardHeading(spider, TURN_TOWARD_PLAYER_STEP);
	if (spider->mHeading > spider->mTargetRotY) {
		SetSuctionAnimation(spider, positiveTurn, IsAnimationFinishing(spider, frames));
	} else if (spider->mHeading < spider->mTargetRotY) {
		SetSuctionAnimation(spider, negativeTurn, IsAnimationFinishing(spider, frames));
	} else {
		SetSuctionAnimation(spider, idle);
	}
}

inline void EncounterQuake(CGame& game)
{
	if (!(game.mStatus.mFlags & SUPPRESS_QUAKE))
		fn_800242A8((CScrnQuake*)game.mQuake, 0.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f);
}

bool BlocksGrab(s32 animation)
{
	switch (animation) {
	case 5:
	case 6:
	case 7:
	case 9:
	case 10:
	case 11:
	case 0x27:
	case 0x28:
	case 0xA1:
	case 0xF6:
	case 0x814:
	case 0x816:
	case 0x817:
	case 0x81F:
	case 0x820:
	case 0x824:
	case 0x879:
	case 0x87A:
	case 0x8C0:
	case 0x8C1:
	case 0x8C2:
	case 0x8C3:
	case 0x8C4:
	case 0x8C5:
		return true;
	default:
		return false;
	}
}
} // namespace

/**
 * @note Address: 0x8010162C
 * @note Size: 0x24FC (US)
 */
extern "C" void fn_8010162C(XObjSpiderBoss* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	CPad pad(0);
	const Vec playerPos = game.mPlayer->mMoveTranslate;
	InfoScrn* info      = (InfoScrn*)game.mInfoScrn;
	CSound* sound       = (CSound*)&game.mSound;
	CStatus& status     = spider->mSpiderStatus;
#if defined(VERSION_PAL)
	const s32 second = lbl_80660D4C;
#else
	const s32 second = 60;
#endif

	switch (spider->mStep) {
	case START_TRACKING:
		spider->mTimer       = rand() % 90 + 90;
		spider->mAttackTimer = rand() % 30 + 30;
		SetSuctionAnimation(spider, 7);
		spider->mStep = TRACK_PLAYER;
		lbl_8065B2EC  = spider->mTargetRotY;
		break;

	case TRACK_PLAYER: {
		spider->mSuctionChargeFrames += frames;
		TurnWithAnimation(spider, playerPos, frames, 7, 9, 8);
		const f32 distance = DistanceBetween(playerPos, spider->mMoveTranslate);
		if (distance <= TRACK_PLAYER_RANGE) {
			if (spider->mSuctionChargeFrames >= 3 * second) {
				spider->mStep = GRAB_WINDUP;
				SetSuctionAnimation(spider, 16);
				// Refresh the windup joint even though its position is discarded.
				GetJointPosition(FindJointByPath(spider->mJObj, lbl_8020AFC0.mGrabWindupJoint, 7));
			}
			if (--spider->mAttackTimer < 0) {
				spider->mAttackTimer = rand() % 60 + 60;
				EncounterQuake(game);
				fn_8010D390(0);
			}
		} else if (--spider->mTimer < 0) {
			spider->mTimer = 30;
			spider->mStep  = COOLDOWN;
			EncounterQuake(game);
			fn_8010D390(0);
		}
		break;
	}

	case GRAB_WINDUP:
		if (IsAnimationFinishing(spider, frames)) {
			fn_8010C0F0(1);
			spider->mTimer = second / frames;
			SetSuctionAnimation(spider, 17);
			spider->mGrabProtectionTimer = 5;
			++spider->mStep;
		}
		break;

	case WAIT_TO_PULL:
		TurnWithAnimation(spider, playerPos, frames, 17, 18, 19);
		if (--spider->mTimer < 0) {
			spider->mTimer       = 3 * second / frames + (second / frames) / 2;
			spider->mAttackTimer = rand() % 30 + 30;
			GetJointPosition(FindJointByPath(spider->mJObj, lbl_8020AFC0.mGrabAttackJoint, 7));
			fn_8010C0F0(2);
			fn_8001E904(sound, SUCTION_SOUND, 255);
			++spider->mStep;
		}
		break;

	case PULL_TOWARD_JOINT: {
		TurnWithAnimation(spider, playerPos, frames, 17, 18, 19);
		if (--spider->mGrabProtectionTimer < 0)
			spider->mGrabProtectionTimer = 0;
		if (BlocksGrab(game.mPlayer->mAnimId))
			spider->mGrabProtectionTimer = 5;

		const f32 distance = DistanceBetween(playerPos, spider->mMoveTranslate);
		if (distance <= GRAB_PLAYER_RANGE && !fn_800D4B60(&game.mPlayer->mLift) && !BlocksGrab(game.mPlayer->mAnimId)
		    && game.mPlayer->mAttachmentRequest < 0 && spider->mGrabProtectionTimer == 0) {
			spider->mStatus.mFlags |= GRAB_OBJECT_FLAG;
			EncounterQuake(game);
			status.mFlags |= XObjSpiderBoss::HOLD_PLAYER;
			game.mPlayer->_980.mFlags = 0x80000000;
			SetSuctionAnimation(game.mPlayer, 1);
			spider->mStrugglePower = 1.0f;
			spider->mGripStrength  = 450.0f;
			++spider->mStep;
			fn_80066190(info, 1, 1);
			status.mFlags &= ~XObjSpiderBoss::PULL_PLAYER;
			fn_8001E904(sound, 0x16001D, 255);
			fn_8001E904(sound, 0x16001E, 255);
			break;
		}

		if (distance <= TRACK_PLAYER_RANGE) {
			status.mFlags |= XObjSpiderBoss::PULL_PLAYER;
			if (--spider->mAttackTimer < 0) {
				spider->mAttackTimer = rand() % 60 + 60;
				EncounterQuake(game);
				fn_8010D390(0);
			}
		} else {
			spider->mSuctionChargeFrames = 0;
			SetSuctionAnimation(spider, 7);
			status.mFlags &= ~XObjSpiderBoss::PULL_PLAYER;
			fn_8001E660(sound, SUCTION_SOUND);
			fn_8010BF80();
			fn_8001E660(sound, SUCTION_SOUND);
			spider->mStep = START_TRACKING;
		}
		if (--spider->mTimer < 0) {
			spider->mSuctionChargeFrames = 0;
			SetSuctionAnimation(spider, 7);
			status.mFlags &= ~XObjSpiderBoss::PULL_PLAYER;
			spider->mStep = START_TRACKING;
			fn_8010BF80();
			fn_8001E660(sound, SUCTION_SOUND);
		}
		break;
	}

	case STRUGGLING:
		if (GameAcceptsMovementInput(game) && (pad.mPad->mButton & STICK_DIRECTIONS)) {
			spider->mGripStrength -= spider->mStrugglePower;
			spider->mStrugglePower = 8.0f;
		}
		if (spider->mStrugglePower > 1.0f)
			--spider->mStrugglePower;
		if (spider->mGripStrength <= 0.0f) {
			if (status.Check(XObjSpiderBoss::OWNS_DRAIN_FLASH)) {
				status.mFlags &= ~XObjSpiderBoss::OWNS_DRAIN_FLASH;
				lbl_8065B2D4 = 0;
				game.mPlayer->vf12C(1, 0, 0, 0, 0.0f);
			}
			spider->mStatus.mFlags &= ~GRAB_OBJECT_FLAG;
			spider->ReleasePlayer(game.mPlayer);
			spider->mSuctionChargeFrames = 0;
			SetSuctionAnimation(spider, 7);
			spider->mStep = START_TRACKING;
			fn_80066190(info, 0, 1);
			fn_8010BF80();
			fn_8001E660(sound, SUCTION_SOUND);
		}
		if (fn_800665E0(info)) {
			SetSuctionAnimation(spider, 7);
			spider->mStep = SUCTION_WAIT_FOR_HUD;
			fn_8010BF80();
			fn_8001E660(sound, SUCTION_SOUND);
		}
		break;

	case COOLDOWN:
		if (--spider->mTimer < 0)
			spider->mStep = START_TRACKING;
		break;

	case SUCTION_WAIT_FOR_HUD:
		if (!fn_800665E0(info) && GameAcceptsMovementInput(game) && game._5D080 == NULL)
			spider->mStep = START_TRACKING;
		break;

	case START_SCRIPTED_TRACKING:
		spider->mTimer = 3 * second / frames;
		SetSuctionAnimation(spider, 7);
		lbl_8065B2EC  = spider->mTargetRotY;
		spider->mStep = SCRIPTED_TRACKING;
		break;

	case SCRIPTED_TRACKING:
		TurnWithAnimation(spider, playerPos, frames, 7, 9, 8);
		if (--spider->mTimer < 0)
			spider->mStep = START_TRACKING;
		break;
	}
}
