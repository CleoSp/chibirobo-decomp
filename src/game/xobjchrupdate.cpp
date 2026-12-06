#include "game/xchr.h"
#include "game/cgame.h"
#include "game/csound.h"
#include "game/efftrail.h"
#include "game/evt.h"
#include "game/gmath.h"
#include "game/infoscrn.h"
#include "game/pointptcl.h"
#include <dolphin/pad.h>
#include <math.h>

extern "C" {
f32 fn_800B1C5C(const CPadOne* pad);
void fn_800A867C(XObjChr* player, u32 frames);
void fn_800CECFC(XActLift* lift, s32 frames);
s32 fn_8009DAA8(XObjChr* player);
void fn_800A7C70(XObjChr* player);
void fn_8009D600(XObjChrLook* look, u32 frames);
void fn_800C39D4(XActTumbleFade* fade, BOOL increase, u32 frames);
void fn_800BE648(XActRadar* radar, u32 frames);
void fn_80095228(PointPtcl* effect, u32 frames);
void fn_800B5C3C(XObjChr* player, u32 frames);
extern PointPtcl* lbl_8037C018[10];

#if defined(VERSION_JP)
extern const s32 lbl_8020A5C4_GGTJ01_01[];
#else
extern const s32 lbl_802098A4[];
#endif
}

// The returned point lies on the contacted floor's edge in world space.
extern "C" CVec fn_800B7898(const XObj* object);

static inline bool CanReadPlayerInput(const CGame& game)
{
	return (game.mStatus.mFlags & 1) && !(game.mStatus.mFlags & 0x22)
	    && !((game.mDvdStatus != 0 || game.mPrevDvdStatus != 0) && !game.mDiskOk) && game._5D080 == NULL;
}

static inline bool CanUseGroundProbe(XObjChr* player)
{
	const s32 attachment = player->GetAttachment();
	if (attachment == 1 || attachment == 2 || attachment == 3)
		return false;
	XActLift& lift = player->mLift;
	if (lift.mState != 0 && (lift.mState != 4 || fn_800D4F0C(&lift) || fn_800D4E30(&lift) || fn_800D4D54(&lift) || fn_800D4C78(&lift)))
		return false;

	return player->mHang.mState == 0 && player->mJump.mState == 0 && player->mLadder.mState == 0 && player->mRope.mState == 0
	    && player->mPush.mState == 0 && player->mTumble.mState == 0 && player->mCopter.mState == XActCopter::IDLE
	    && player->mPopper.mState == XActPopper::IDLE && player->mRadar.mState == XActRadar::IDLE;
}

static inline void UpdateGroundProbe(XObjChr* player, const CPadOne& pad, const CGame& game)
{
	if (!CanReadPlayerInput(game) || !CanUseGroundProbe(player)) {
		player->mProbeContact    = -1;
		player->mContactDistance = 2.0f;
		return;
	}

	const s32 contact = player->_9CC;
	if (player->mProbeContact < 0 && !player->mContactPromptDisabled && (pad.mTrigger & PAD_BUTTON_A) && !(game.mStatus.mFlags & 0x100)
	    && (contact < 0 || contact == player->mSupportIndices[0]
	        || (!fn_800D4FE8(&player->mLift) && (game.GetObject(contact)->mStatus.mFlags & 0x20)))) {
		player->mContactDistance = 2.0f;
		do {
			player->mProbeContact = fn_800ABDF8(player, player->mContactDistance);
			if (player->mProbeContact >= 0) {
				const XObj* object           = game.GetObject(player->mProbeContact);
				player->mProbeObjectPosition = object->mMoveTranslate;
				player->mProbeFloor          = object->_784;
				player->mProbeApproach       = fn_800B7898(object);
				break;
			}
			player->mContactDistance += 1.0f;
		} while (player->mContactDistance <= 10.0f);
	}

	if (player->mProbeContact >= 0) {
		const f32 x             = player->mProbeApproach.x - player->mMoveTranslate.x;
		const f32 z             = player->mProbeApproach.z - player->mMoveTranslate.z;
		player->mStickAngle     = WrapAngle((f32)atan2(x, z)) - game._E5DEC[1];
		player->mStickMagnitude = 0.8f;
	}
}

static inline f32 GetStickStrength(const XObjChr* player)
{
	f32 strength = 1.2f * player->mStickMagnitude;
	if (player->mHang.mState == 0 && player->mJump.mState == 0 && player->mLadder.mState == 0 && player->mRope.mState == 0
	    && player->mPush.mState == 0 && player->mTumble.mState == 0 && player->mCopter.mState == XActCopter::IDLE
	    && (player->mPopper.mState == XActPopper::IDLE || player->mPopper.mState == XActPopper::CHARGING
	        || player->mPopper.mState == XActPopper::WAIT_FOR_SHOT)
	    && player->mRadar.mState == XActRadar::IDLE)
		strength *= 1.2f;
	if (strength > 0.0f && strength < 0.5f)
		strength = 0.5f;
	if (strength > 1.0f)
		strength *= strength;
	return strength;
}

static inline f32 GetSpecialSteeringAngle(const XObjChr* player, u32 frames)
{
	const f32 stick    = player->mStickAngle;
	const f32 yaw      = player->mMoveRotate.mTarget.y;
	const f32 turnRate = (2.0f * DEG2RAD) * frames;
	if (stick >= -HALF_PI && stick <= HALF_PI)
		return WrapAngle(yaw + turnRate * (stick / HALF_PI));
	if (stick >= HALF_PI && stick <= 130.0f * DEG2RAD)
		return WrapAngle(yaw + turnRate * ((130.0f * DEG2RAD - stick) / (40.0f * DEG2RAD)));
	if (stick <= -HALF_PI && stick >= -130.0f * DEG2RAD)
		return WrapAngle(yaw + turnRate * ((-130.0f * DEG2RAD - stick) / HALF_PI));
	return -WrapAngle(stick + yaw);
}

static inline f32 SteerWithStick(XObjChr* player, const CPadOne& pad, const CGame& game, u32 frames, f32& strength)
{
	if (game.mStatus.mFlags & 0x100) {
		if (game.mStatus.mFlags & 0x200)
			return GetSpecialSteeringAngle(player, frames);
		strength = 0.0f;
		return NAN;
	}

	const f32 yaw     = player->mMoveRotate.y;
	const f32 heading = player->mStickAngle + game._E5DEC[1];
	if (player->mHang.mState == 5) {
		const f32 offset = WrapAngle(heading - yaw);
		if (offset >= 30.0f * DEG2RAD && offset < 150.0f * DEG2RAD) {
			player->mHang.mMoveDirection = -1;
			strength                     = 0.5f;
			return TWO_PI + WrapAngle(HALF_PI + yaw);
		}
		if (offset >= 210.0f * DEG2RAD && offset < 330.0f * DEG2RAD) {
			player->mHang.mMoveDirection = 1;
			strength                     = 0.5f;
			return TWO_PI + WrapAngle(yaw - HALF_PI);
		}
		player->mHang.mMoveDirection = 0;
		strength                     = 0.0f;
		return NAN;
	}

	XActCopter& copter = player->mCopter;
	if (copter.mState == XActCopter::GLIDE) {
		copter.mMoveDirection = 1;
		return WrapAngle(heading);
	}
	if (copter.mState == XActCopter::DESCEND || copter.mState == XActCopter::DESCEND_ANIM_38
	    || copter.mState == XActCopter::DESCEND_ANIM_1A) {
		if ((game.mStatus.mFlags & 0x40000000) && player->mParams.mBattery <= 0.0f
		    && fn_800665E0(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn))) {
			strength = 0.0f;
			return NAN;
		}
		copter.mMoveDirection = 1;
		strength *= 0.75f;
		return WrapAngle(heading);
	}

	if (player->mPopper.mState == XActPopper::RETURN_TO_READY || player->mPopper.mState == XActPopper::CHARGING
	    || player->mPopper.mState == XActPopper::WAIT_FOR_SHOT)
		return WrapAngle(heading);

	if (player->mRope.mState == XActRope::CLIMBING) {
		if (pad.mStickY > 0.1f) {
			player->mRope.mMoveDirection = XActRope::CLIMB_UP;
			const s32 anim               = player->mAnimId;
			strength                     = (anim == 139 || anim == 138) ? 0.32f : (anim == 141 || anim == 140) ? 0.12f : 0.0f;
		} else if (pad.mStickY < -0.1f) {
			player->mRope.mMoveDirection = XActRope::SLIDE_DOWN;
			strength                     = 0.4f;
		} else {
			player->mRope.mMoveDirection = XActRope::HOLD;
		}
		return NAN;
	}
	if (player->mLadder.mState == XActLadder::CLIMBING) {
		if (pad.mStickY > 0.1f) {
			player->mLadder.mMoveDirection = 1;
			strength                       = 0.0f;
		} else if (pad.mStickY < -0.1f) {
			player->mLadder.mMoveDirection = -1;
			strength                       = 0.0f;
		} else {
			player->mLadder.mMoveDirection = 0;
		}
		return NAN;
	}

	XActPush& push = player->mPush;
	if (push.mState == XActPush::HOLDING) {
		const f32 offset    = WrapAngle(HALF_PI + (heading - yaw));
		const bool forward  = offset >= 0.0f && offset < PI;
		push.mMoveDirection = forward ? XActPush::PUSH : XActPush::PULL;
		strength            = push.mTarget != NULL && !push.mTargetClamped ? 1.5f : 0.0f;
		return TWO_PI + WrapAngle(forward ? yaw : PI + yaw);
	}
	return WrapAngle(heading);
}

static inline void ReleaseMovementStick(XObjChr* player, f32& strength)
{
	if (player->mHang.mState == 5 && player->mHang.mMoveDirection != 0) {
		player->mHang.mMoveDirection = 0;
	} else if (player->mCopter.mState == XActCopter::GLIDE && player->mCopter.mMoveDirection != 0) {
		player->mCopter.mMoveDirection = 0;
	} else if (player->mRope.mState == XActRope::CLIMBING) {
		if (player->mAnimId == 139 || player->mAnimId == 141) {
			player->mRope.mMoveDirection = XActRope::FINISH_CLIMB_STEP;
			strength                     = player->mAnimId == 139 ? 0.32f : 0.12f;
		} else {
			player->mRope.mMoveDirection = XActRope::HOLD;
		}
	} else if (player->mLadder.mState == XActLadder::CLIMBING && player->mLadder.mMoveDirection != 0) {
		player->mLadder.mMoveDirection = 0;
	} else if (player->mPush.mState == XActPush::HOLDING && player->mPush.mMoveDirection != 0) {
		player->mPush.mMoveDirection = 0;
	}
	player->_9AAC = NAN;
	player->_9AA8 = NAN;
}

static inline f32 GetMovementHeading(XObjChr* player, const CPadOne& pad, const CGame& game, u32 frames, f32& strength)
{
	f32 heading = NAN;
	if (strength > 0.0f) {
		heading = SteerWithStick(player, pad, game, frames, strength);
		if (__fpclassifyf(player->_9AA8) != FP_NAN)
			heading = player->_9AA8 + (player->mStickAngle - player->mCameraStickAngle);
		player->_9AAC = heading;
	} else {
		ReleaseMovementStick(player, strength);
	}

	if (__fpclassifyf(player->_9AA8) == FP_NAN) {
		player->mCameraStickAngle = player->mStickAngle;
	} else if (Abs(player->mStickAngle - player->mCameraStickAngle) >= 3.0f * DEG2RAD) {
		player->_9AAC             = NAN;
		player->_9AA8             = NAN;
		player->mCameraStickAngle = player->mStickAngle;
	}

	if (__fpclassifyf(player->_12DF8) != FP_NAN)
		heading = player->_12DF8;
	return heading;
}

static inline u32 PackCarryColor(const Vec& color)
{
	return ((u32)color.x << 24) | ((u32)color.y << 16) | ((u32)color.z << 8);
}

static inline void UpdateSuitFrames(XObjChr* player)
{
	for (XObjChrItemAnim* item = lbl_80226130; item->mItem >= 0; ++item) {
		if (item->mItem == player->mSuit) {
			HSD_JObj* joint     = GetJointByPath(player->mJObj, item->mPath, item->mDepth);
			HSD_AObj* animation = GetAObj(joint);
			if (animation != NULL)
				item->mStartFrame = HSD_AObjGetCurrentFrame(animation);
		}
	}
}

static inline void CompleteScriptedMovement(XObjChr* player)
{
	if (__fpclassifyf(player->_12DF8) == FP_NAN)
		return;

	CObjVec& position = player->mMoveTranslate;
	Vec& target       = position.mTarget;
	if (position.x != target.x || position.y != target.y || position.z != target.z) {
		if (!(PSVECDistance(&position, &target) <= 0.000001f))
			return;
		player->SetPos(target, 0);
	}
	position.mSpeed.Set(0.0f, 0.0f, 0.0f);
	player->_12DF8 = NAN;
}

static inline void UpdatePlayerParticles(XObjChr* player, PlayerTrailState& trail, u32 frames)
{
#if defined(VERSION_JP)
	const s32* path = lbl_8020A5C4_GGTJ01_01;
#else
	const s32* path = lbl_802098A4;
#endif
	s32 headPath[7];
	for (s32 i = 0; i < 7; ++i)
		headPath[i] = path[i];
	const CVec head      = fn_8007E7C8(player, 7, headPath);
	XObjChrLook& look    = player->mLook;
	look.mMarkerOffset.x = 0.0f;
	look.mMarkerOffset.y = (head.y - player->mMoveTranslate.y) + 3.0f * player->mMoveScale.y;
	look.mMarkerOffset.z = 0.0f;
	fn_8009D600(&look, frames);
	player->mPlug.vfA4(frames);
	fn_80024D84(&player->mPtcl, frames);
	fn_800C39D4(&player->mTumble.mFade, player->mTumble.mState == 2 || player->mTumble.mState == 16, frames);
	fn_800BE648(&player->mRadar, frames);
	for (s32 i = 0; i < 10; ++i) {
		PointPtcl* effect = lbl_8037C018[i];
		if (effect != NULL) {
			fn_80095228(effect, frames);
			effect = lbl_8037C018[i];
			if (effect->mState == 0 && effect->mPending == 0)
				lbl_8037C018[i] = NULL;
		}
	}
	fn_800940A4(&trail.mTrail, frames);
}

static inline void UpdateSpinTumble(XObjChr* player, PlayerTrailState& trail)
{
	if (!player->mPadReset)
		return;

	trail.mPreviousYaw  = trail.mYaw;
	trail.mYaw          = WrapAngle(player->mMoveRotate.y);
	trail.mPreviousTurn = trail.mTurn;
	trail.mTurn         = trail.mYaw - trail.mPreviousYaw;
	if (trail.mTurn > PI)
		trail.mTurn -= TWO_PI;
	else if (trail.mTurn < -PI)
		trail.mTurn += TWO_PI;

	if (player->mLift.mState != 0 || player->mCopter.mState != XActCopter::IDLE || player->mPopper.mState == XActPopper::CHARGING) {
		trail.mAccumulatedTurn = 0.0f;
	} else {
		trail.mAccumulatedTurn += trail.mTurn;
		if (trail.mTurn * trail.mPreviousTurn <= 0.0f || Abs(trail.mTurn) < 10.0f * DEG2RAD)
			trail.mAccumulatedTurn = 0.0f;
	}

	const s32 turns = (s32)(trail.mAccumulatedTurn / TWO_PI);
	if (turns >= 5 || turns <= -5) {
		player->mTumble.mState = 10;
		trail.mAccumulatedTurn = 0.0f;
	}
}

static inline void FinishPlayerFrame(XObjChr* player, u32 frames)
{
	f32& tolerance = player->mJointClamp;
	const f32 step = 0.01f * frames;
	if (tolerance < player->mJointClampTarget) {
		tolerance += step;
		if (tolerance > player->mJointClampTarget)
			tolerance = player->mJointClampTarget;
	} else if (tolerance > player->mJointClampTarget) {
		tolerance -= step;
		if (tolerance < player->mJointClampTarget)
			tolerance = player->mJointClampTarget;
	}

	if (player->_158BC > 0) {
		player->_158BC -= frames;
		if (player->_158BC < 0)
			player->_158BC = 0;
	}
	if (player->_158B8 > 0 && player->_158BC == 0) {
		switch (player->_158B8) {
		case 1:
			player->mJointRot[1].mMode   = 2;
			player->mJointRot[1].mTarget = 0.0f;
			player->mJointRot[1].mLookAt = NULL;
			break;
		case 2:
			player->mTumble.mState = 13;
			break;
		}
		player->_158B8 = 0;
	}
	fn_800B5C3C(player, frames);
}

/**
 * @note Address: 0x800B5E34
 * @note Size: 0x1A64
 */
// XObjChr's update override.
extern "C" void fn_800B5E34(XObjChr* player, u32 frames)
{
	CGame& game       = lbl_8025C400;
	CPadOne& pad      = *reinterpret_cast<CPadOne*>(player->mPad);
	XObjChrMenu& menu = player->mMenu;
	if (player->mPadReset && !menu.IsOpen() && !player->mOXMenu.mStarted && game._8580 == 0 && !player->mSuitChangeStep)
		pad.Update(frames);
	else
		pad.Clear();

	if ((menu.mAtc.mOpen > 0 || menu.mDrs.mOpen > 0) && player->mTumble.mState != 0) {
		fn_8001E904(reinterpret_cast<CSound*>(&game.mSound), 0x86, 0xFF);
		if (menu.mAtc.mMenuType != 3)
			menu.mSel = menu.mPrevSel;
		menu.mAtc.Select(0);
		menu.mDrs.Select(0);
	}

	player->mPreviousStickMagnitude = player->mStickMagnitude;
	player->mPreviousStickAngle     = player->mStickAngle;
	player->mStickMagnitude         = CanReadPlayerInput(game) ? fn_800B1C5C(&pad) : 0.0f;
	player->mStickAngle             = player->mStickMagnitude > 0.0f ? -(f32)atan2(pad.mStickX, pad.mStickY) : -1.0f;
	UpdateGroundProbe(player, pad, game);

	player->_A18 &= ~0x80;
	f32 strength = GetStickStrength(player);
	f32 heading  = GetMovementHeading(player, pad, game, frames, strength);

	const f32 movementScale = fn_800B35CC(player, frames);
	if (movementScale == 0.0f) {
		strength = 0.0f;
		heading  = NAN;
	} else {
		strength *= movementScale;
	}

	fn_800B9134(player);
	fn_800AC660(player, frames, strength, heading);
	fn_800AB6E0(player, frames);
	fn_80090ED4(player, frames);
	player->mCopterObj.vfA4(frames);
	player->mPopperObj.vfA4(frames);
	player->mRadarObj.vfA4(frames);
	player->mOXObj.vfA4(frames);
	for (s32 i = 0; i < 9; ++i)
		player->mSuitObj[i].vfA8(frames);

	XActLift& lift = player->mLift;
	if (fn_800D4F0C(&lift) || fn_800D4E30(&lift) || fn_800D4C78(&lift)) {
		lift.mTarget->mColors[1] = PackCarryColor(player->mColorStep[0].mValue);
		lift.mTarget->mColors[0] = PackCarryColor(player->mColorStep[1].mValue);
	}
	UpdateSuitFrames(player);
	CompleteScriptedMovement(player);

	if (player->mJump.mState == XActJump::FALLING || player->mJump.mState == XActJump::FALL_FROM_LEDGE
	    || player->mHang.mState == XActHang::FALLING || player->mRope.mState == XActRope::FALLING
	    || player->mLadder.mState == XActLadder::FALLING || player->mCopter.mState == XActCopter::DESCEND_WITH_MOTION)
		player->mFallDistance += player->_264.y - player->mMoveTranslate.y;
	else
		player->mFallDistance = 0.0f;

	fn_800A867C(player, frames);
	fn_800CECFC(&player->mLift, frames);
	fn_800C494C(&player->mPush, frames);
	player->mFloorType = fn_8009DAA8(player);
	fn_800A7C70(player);

	PlayerTrailState& trail = GetPlayerTrailState();
	UpdatePlayerParticles(player, trail, frames);
	UpdateSpinTumble(player, trail);
	FinishPlayerFrame(player, frames);
}

/**
 * @note Address: 0x800B7898
 * @note Size: 0x64
 */
extern "C" CVec fn_800B7898(const XObj* object)
{
	return object->mMoveTranslate + object->mEdges[object->_784]._00;
}
