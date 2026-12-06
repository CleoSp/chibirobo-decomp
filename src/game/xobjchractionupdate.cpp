#include "game/xchr.h"
#include "game/cgame.h"
#include "game/ccamera.h"
#include "game/csound.h"
#include "game/cvec.h"
#include "game/xobjmap.h"
#include "game/gmath.h"
#include "game/hsd_cobj.h"
#include "game/video.h"
#include "game/cprimitive.h"
#include <dolphin/pad.h>
#include <stdlib.h>

extern "C" {
#include <dolphin/mtx/mtx.h>

void fn_800D0F4C(XActLift* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);
void fn_800CBDCC(XActHang* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);
void fn_800C3A80(XActTumble* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);
void fn_800C0090(XActPopper* action, s32 anim, const HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);
void fn_800BE930(XActRadar* action, s32 anim, const HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);
void fn_800A9DBC(XObjChr* player, u32 frames);
void fn_800A9590(XObjChr* player, u32 frames);
f32 fn_800A4574(XObjChr* player);
void fn_8009F7D0(XObjChr* player, const Vec* position);
BOOL fn_8009FC60(XObjChr* player, XObj* object);
void fn_80097284(XObjChrMenu* menu, s32 result);
bool IsEventScriptActive(const CGame* game);
void SetObjectXAndTarget(CObjVec* value, f32 x);
void SetObjectZAndTarget(CObjVec* value, f32 z);
f32 GetVectorDistance(const Vec* a, const Vec* b);
void fn_800B2ED8(CObjVec* value, const Vec& position);
u8 fn_800B2E80(const XActHang* action);
u8 fn_800B2E44(const XActJump* action);
u8 fn_800B2E18(const XActLadder* action);
u8 fn_800B2DE4(const XActRope* action);
u8 fn_800B2DC0(const XActTumble* action);
u8 fn_800B2D6C(const XActCopter* action);
u32 fn_800B2D08(const CGame* game, u32 mask);
void fn_800B2BD0(XObjPlug* plug, BOOL resetJoint);
void fn_800B2BB0(XObjChr* player, s32 state, BOOL restart);
f32 fn_800B259C(const Vec* a, const Vec* b);
f32 fn_800B2340();
f32 fn_800B22F8();
void fn_800B21EC(XObjChr* player);
f32 fn_800B20CC(const Vec* from, const Vec* to);
u8 fn_800B1E0C(void*, const Vec* pos, CXObj* object);
f32 fn_800B1C5C(const CPadOne* pad);
f32 fn_800B1C14(void*);
f32 fn_800B1BCC(void*);
f32 fn_800B1B84(void*);
extern s32 lbl_80660004;
extern s32 lbl_80660008;
extern s32 lbl_8066000C;
extern s32 lbl_80660010;
extern s32 lbl_80660014;
extern s32 lbl_80660018;
#if defined(VERSION_JP)
extern s32 lbl_80635680;
extern const s32 lbl_80225968_GGTJ01_01[9];
#else
extern s32 lbl_8065B268;
extern const s32 lbl_80226300[9];
#endif
}

static inline bool CanSelectLocomotion(const XObjChr* player)
{
	return (player->mLift.mState == 0 || player->mLift.mState == 4) && player->mHang.mState == 0 && player->mJump.mState == 0
	    && player->mLadder.mState == 0 && player->mRope.mState == 0 && player->mPush.mState == 0 && player->mTumble.mState == 0
	    && player->mCopter.mState == XActCopter::IDLE
	    && (player->mPopper.mState == XActPopper::IDLE || player->mPopper.mState == XActPopper::CHARGING
	        || player->mPopper.mState == XActPopper::WAIT_FOR_SHOT)
	    && player->mRadar.mState == XActRadar::IDLE;
}

static inline f32 LocomotionScale(XObjChr* player)
{
	f32 scale = player->mLift.mState == 4 && fn_800D4FE8(&player->mLift) ? 1.135f : 1.0f;
#if defined(VERSION_PAL)
	scale *= 60.0f / FRAME_RATE;
#endif
	return scale;
}

static inline f32 ClampAnimRate(f32 rate, f32 minimum)
{
	if (rate > 1.0f)
		rate = 1.0f;
	if (rate < minimum)
		rate = minimum;
	return rate;
}

// A gait change carries the current animation phase into the new animation.
static inline void ChangeGait(XObjChr* player, s32 anim, f32 rate)
{
	HSD_AObj* animation = GetAObj(player->mJObj);
	f32 frame           = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
	f32 end             = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
	player->_94F8       = frame + 4.0f;
	if (player->_94F8 >= end)
		player->_94F8 -= end;
	player->SetAnim(anim, FALSE, NULL, NULL, NULL, player->_94F8, rate, 0.0f, 10.0f);
}

static inline void SetStandingAnimation(XObjChr* player)
{
	player->SetAnim(0x11, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
	player->_A2C = 3;
}

static inline void SetStationaryGait(XObjChr* player)
{
	s32 attachment = player->GetAttachment();
	if (attachment == 1 || attachment == 3)
		player->SetAnim(0x4A, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
	else
		SetStandingAnimation(player);
}

static inline void PickIdleAnimation(XObjChr* player, const HSD_AObj* animation)
{
	if (!(animation->flags & (AOBJ_REWINDED | AOBJ_NO_ANIM)))
		return;

	if (player->_A2C > 0)
		--player->_A2C;
	if (player->_A2C != 0 || !(player->_980.mFlags & 4))
		return;

	s32 anim = 0x11;
	if (lbl_8025C400._5D080 == NULL && (player->_9CC < 0 || player->_9CC == player->mSupportIndices[0])) {
		s32 pick = rand();
		if ((pick & 3) == 0) {
			switch (pick & 0x30) {
			case 0x10:
				anim = 1;
				break;
			case 0x20:
				anim = 2;
				break;
			case 0x30:
				anim = 0x12;
				break;
			default:
#if defined(VERSION_JP)
				anim = lbl_80225968_GGTJ01_01[player->mSuit];
#else
				anim = lbl_80226300[player->mSuit];
#endif
				break;
			}
			player->_A2C = 5 + rand() % 10;
		}
	}
	player->SetAnim(anim, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
}

/**
 * @note Address: 0x800AA070
 * @note Size: 0x1670
 */
extern "C" void fn_800AA070(XObjChr* player, s32, const HSD_AObj* animation, u32, f32, f32)
{
	const CPadOne* pad = reinterpret_cast<const CPadOne*>(player->mPad);
	f32 stick          = 0.0f;
	if (!(lbl_8025C400.mStatus.mFlags & 0x20ULL) && lbl_8025C400._5D080 == NULL)
		stick = sqrtf(pad->mStickX * pad->mStickX + pad->mStickY * pad->mStickY);

	if (stick == 0.0f && player->mProbeContact >= 0)
		stick = 0.8f;
	if (stick > 0.0f && (lbl_8025C400.mStatus.mFlags & 0x100ULL) && !(lbl_8025C400.mStatus.mFlags & 0x200ULL))
		stick = 0.0f;

	const bool movingToHeading = __fpclassifyf(player->_12DF8) != FP_NAN;
	if (movingToHeading)
		stick = PSVECMag(&player->mMoveTranslate.mSpeed);

#if defined(VERSION_JP)
	const s32 speedPenalty = lbl_80635680;
#else
	const s32 speedPenalty = lbl_8065B268;
#endif
	f32 gaitSpeed;
	if (speedPenalty >= 1) {
		f32 scale = 1.0f - 0.15f * speedPenalty;
		if (scale < 0.7f)
			scale = 0.7f;
		gaitSpeed = player->mLocomotionSpeed / scale;
	} else {
		gaitSpeed = player->mLocomotionSpeed / LocomotionScale(player);
	}

	if (CanSelectLocomotion(player)) {
		f32 displacement = PSVECDistance(&player->_988, &player->_988.mTarget);
		if (displacement / LocomotionScale(player) >= 3.0f) {
			player->SetAnim(0x79, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 30.0f);
		} else if (player->mAnimId == 0x79 || player->mAnimId == 0x89 || player->mAnimId == 0xE0) {
			SetStandingAnimation(player);
		}
	}

	if (!CanSelectLocomotion(player))
		return;

	switch (player->mAnimId) {
	case 0:
	case 1:
	case 2:
	case 8:
	case 0x11:
	case 0x12:
	case 0x4A:
	case 0xA1:
	case 0xA3:
	case 0x822:
	case 0x874:
	case 0x894:
	case 0x8B2:
	case 0xCF7:
	case 0xCF8:
	case 0xCF9:
	case 0xCFA:
	case 0xCFB:
	case 0xCFC:
	case 0xCFD: {
		if (lbl_8025C400._5D080 != NULL && !movingToHeading
		    && (player->mCopterObj.mVisible || player->mPopperObj.mVisible || player->mRadarObj.mVisible || player->mOXObj.mVisible))
			break;

		if (stick != 0.0f) {
			player->SetAnim(3, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			player->_A2C = 0;
		} else if (player->mLift.mState == 0 && player->mScriptContact < 0 && player->mSuitChangeStep == SUIT_CHANGE_IDLE) {
			s32 attachment = player->GetAttachment();
			if (attachment == 1 || attachment == 3)
				player->SetAnim(0x4A, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			else if (attachment == 2)
				player->SetAnim(0x822, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			else if ((lbl_8025C400.mStatus.mFlags & 0x100ULL) || player->mAnimId != 0)
				SetStandingAnimation(player);
			else
				PickIdleAnimation(player, animation);
		}
		break;
	}
	case 3:
	case 0xC:
	case 0x818:
	case 0x896:
		if (stick == 0.0f)
			SetStationaryGait(player);
		else if (gaitSpeed >= 1.25f)
			ChangeGait(player, 0x77, ClampAnimRate(0.5f * gaitSpeed, 0.7f));
		else
			player->SetAnimRate(ClampAnimRate(gaitSpeed, 0.5f), 0x5A0);
		break;

	case 0x77:
	case 0x88:
	case 0x882:
	case 0x897:
		if (gaitSpeed < 1.25f)
			ChangeGait(player, 3, ClampAnimRate(gaitSpeed, 0.5f));
		else if (gaitSpeed >= 1.9f)
			ChangeGait(player, 4, ClampAnimRate(0.5f * gaitSpeed, 0.7f));
		else
			player->SetAnimRate(ClampAnimRate(0.5f * gaitSpeed, 0.7f), 0x5A0);
		break;

	case 4:
	case 0xD:
	case 0x819:
	case 0x898:
		if (gaitSpeed < 1.25f)
			ChangeGait(player, 3, ClampAnimRate(gaitSpeed, 0.5f));
		else if (gaitSpeed < 1.9f)
			ChangeGait(player, 0x77, ClampAnimRate(gaitSpeed, 0.5f));
		else
			player->SetAnimRate(ClampAnimRate(0.5f * gaitSpeed, 0.7f), 0x5A0);
		break;
	}
}

static inline void UpdateSuitJointAnimations(XObjChr* player)
{
	for (XObjChrItemAnim* entry = lbl_80226130; entry->mItem >= 0; ++entry) {
		if (entry->mItem == player->mSuit) {
			HSD_JObj* joint = GetJointByPath(player->mJObj, entry->mPath, entry->mDepth);
			if (GetAObj(joint) == NULL) {
				CJArchive& archive            = player->mSuitObj[player->mSuit].mArchive;
				HSD_AnimJoint* jointAnim      = archive.GetAnimJoint(0, entry->mDepth, entry->mPath);
				HSD_MatAnimJoint* matAnim     = archive.GetMatAnimJoint(0, entry->mDepth, entry->mPath);
				HSD_ShapeAnimJoint* shapeAnim = archive.GetShapeAnimJoint(0, entry->mDepth, entry->mPath);
				HSD_JObjAddAnim(joint, jointAnim, matAnim, shapeAnim);
				HSD_JObjReqAnim(joint, entry->mStartFrame);
			}
		}
	}
}

static inline void UpdateHitFlash(XObjChr* player, u32 frames)
{
	if (player->_A34 > 0) {
		player->_A34 -= frames;
		if (player->_A34 < 0)
			player->_A34 = 0;
		++player->_A38;

		CScrnColor* screen = reinterpret_cast<CScrnColor*>(lbl_8025C400.mHitFlashColor);
		if (player->_A34 > 0) {
			f32 red = 128.0f * (player->_A34 / FRAME_RATE);
			player->vf12C(1, (u8)red, 0, 0, 0.0f);
			fn_80023EE0(screen, (u8)red, 0, 0, 0, (u8)red, 0, 0, 0, 0.0f);
		} else {
			player->vf12C(1, 0, 0, 0, 0.0f);
			fn_80023EE0(screen, 0, 0, 0, 0, 100, 100, 200, 0, 0.0f);
		}
	}
}

/**
 * @note Address: 0x800AB6E0
 * @note Size: 0x718
 */
extern "C" void fn_800AB6E0(XObjChr* player, u32 frames)
{
	if (!(player->_980.mFlags & 0x80000000)) {
		HSD_AObj* animation = GetAObj(player->mJObj);
		if (animation == NULL)
			return;

		const s32 anim     = player->mAnimId;
		const f32 frame    = HSD_AObjGetCurrentFrame(animation);
		const f32 endFrame = HSD_AObjGetEndFrame(animation);

		// Earlier actions can switch animations. Later actions still get the original sample.
		fn_800D0F4C(&player->mLift, anim, animation, frames, frame, endFrame);
		fn_800CBDCC(&player->mHang, anim, animation, frames, frame, endFrame);
		fn_800CA0B4(&player->mJump, anim, animation, frames, frame, endFrame);
		fn_800C7BC4(&player->mLadder, anim, animation, frames, frame, endFrame);
		fn_800C5B98(&player->mRope, anim, animation, frames, frame, endFrame);
		fn_800C5270(&player->mPush, anim, animation, frames, frame, endFrame);
		fn_800C3A80(&player->mTumble, anim, animation, frames, frame, endFrame);
		fn_800C2EB8(&player->mCopter, anim, animation, frames, frame, endFrame);
		fn_800C0090(&player->mPopper, anim, animation, frames, frame, endFrame);
		fn_800BE930(&player->mRadar, anim, animation, frames, frame, endFrame);

		if (player->mAttachmentRequest < 0 && !(lbl_8025C400.mStatus.mFlags & 0x400ULL))
			fn_800AA070(player, anim, animation, frames, frame, endFrame);

		switch (anim) {
		case 0x5D:
			if (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED))
				player->SetAnim(0x5E, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			break;
		case 0x5F:
		case 0x78:
		case 0xEF:
		case 0x13B:
			if (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) {
				player->SetAnim(0x11, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
				player->_A2C = 3;
			}
			break;
		}
	}

	fn_800A9DBC(player, frames);
	s32 attachment = player->GetAttachment();
	if ((attachment == 1 || attachment == 3) && player->mAttachmentRequest < 0 && player->mAttachmentIdleJoint->aobj == NULL) {
		HSD_JObjAddAnimAll(player->mAttachmentIdleJoint, player->mAttachmentIdleAnim, NULL, NULL);
		HSD_JObjReqAnimAll(player->mAttachmentIdleJoint, 0.0f);
	}

	UpdateSuitJointAnimations(player);
	fn_800A9590(player, frames);
	player->mJointRot[1].Update(frames);
	player->mJointRot[2].Update(frames);
	UpdateHitFlash(player, frames);
}

static inline bool CanApproachSupport(XObj* object, const XObjChr* player, f32 minimumTop)
{
	if (object->vf128() != NULL)
		return true;

	const u64 flags          = object->mStatus.mFlags;
	const bool raisedSupport = (flags & 0x0000000100000000ULL) && object->_77C > minimumTop;

#if defined(VERSION_JP)
	// Japan rev 1 permits additional support contacts while the game flag is set.
	const bool alternateContact = (lbl_8025C400.mStatus.mFlags & 0x0000080000000000ULL) != 0;
	if ((flags & 0x0000008000000000ULL) && alternateContact)
		return true;
	if ((flags & 0x0000000200000000ULL) && alternateContact) {
		const f32 heightDifference = Abs(object->_780 - player->mMoveTranslate.y);
		return raisedSupport || (heightDifference != 0.0f && heightDifference <= 12.5f);
	}
#endif

	if (flags & 0x0000000800000000ULL) {
		if (object->_784 == 0 && object->_780 > player->_77C) {
			const f32 x        = object->mMoveTranslate.x - player->mMoveTranslate.x;
			const f32 z        = object->mMoveTranslate.z - player->mMoveTranslate.z;
			const f32 approach = WrapAngle((f32)atan2(x, z) - object->mMoveRotate.y);
			return raisedSupport || (approach >= 2.0f * THIRD_PI && approach <= 4.0f * THIRD_PI);
		}
	} else if ((flags & 0x0000001000000000ULL) && object->_784 == 0 && object->_780 > player->_77C) {
		return true;
	}
	return raisedSupport;
}

/**
 * @note Address: 0x800ABDF8
 * @note Size: 0x868
 */
extern "C" s32 fn_800ABDF8(XObjChr* player, f32 extraReach)
{
	const XObjFloor& shape = player->mFloors[0];
	const f32 scale        = player->mMoveScale.x;
	const f32 radius       = scale * (shape._14[0] / 100.0f);
	const f32 height       = scale * (shape._04[1] / 100.0f + shape._14[1] / 100.0f);
	const f32 minimumTop   = player->mMoveTranslate.y + 1.0f;
	const CVec position(player->mMoveTranslate);
	f32 bestFloor  = NAN;
	s32 bestObject = -1;

	for (s32 i = 0; i < lbl_8025C400.mObjectCount; ++i) {
		XObj* object    = lbl_8025C400.GetObject(i);
		const u64 flags = object->mStatus.mFlags;
		if ((flags & 0x10001ULL) != 0x10001ULL || (flags & 0x10000000ULL) || object->mId == player->mId || object->GetKind() >= 10000
		    || object->GetPool() == 7)
			continue;
		if (player->mSupportIndices[0] >= 0 && lbl_8025C400.GetObject(player->mSupportIndices[0]) == object)
			continue;
		if (flags & (0x0000020000000000ULL | 0x00100000ULL | 0x0002000000000000ULL))
			continue;

		const f32 x = object->mMoveTranslate.x - position.x;
		const f32 z = object->mMoveTranslate.z - position.z;
		if (sqrtf(x * x + z * z) > 100.0f + (0.9f * radius + object->_6F8))
			continue;

		CVec from(position);
		CVec to(position);
		CVec push, contact;
		if ((object->vfFC(&from, &to, radius + extraReach, height, &push, &contact, NULL, 0) & 3) != 3)
			continue;

		// Run the floor update even on a hit that ranks below the current choice.
		fn_8008C7CC(object);
		if (bestObject >= 0 && __fpclassifyf(bestFloor) != FP_NAN && !(object->_77C > bestFloor))
			continue;

		if (CanApproachSupport(object, player, minimumTop)) {
			bestFloor  = object->_780;
			bestObject = i;
		}
	}
	return bestObject;
}

static inline CVec SupportDelta(const XObj* target)
{
	return target->mMoveTranslate - static_cast<const Vec&>(target->_264);
}

static inline bool CanFollowGroundSupport(const XObjChr* player)
{
	switch (player->mCopter.mState) {
	case XActCopter::GLIDE:
	case XActCopter::DESCEND:
	case XActCopter::DESCEND_WITH_MOTION:
	case XActCopter::DESCEND_ANIM_38:
	case XActCopter::DESCEND_ANIM_1A:
		return false;
	}
	return player->mPush.mState != 2 || player->mPush.mTarget == NULL;
}

static inline bool ClimbAndPushIdle(const XObjChr* player)
{
	return player->mHang.mState == 0 && player->mJump.mState == 0 && player->mLadder.mState == 0 && player->mRope.mState == 0
	    && player->mPush.mState == 0;
}

static inline bool AllLocomotionActionsIdle(const XObjChr* player)
{
	return ClimbAndPushIdle(player) && player->mTumble.mState == 0 && player->mCopter.mState == XActCopter::IDLE
	    && player->mRadar.mState == XActRadar::IDLE;
}

static inline bool AllowsExternalMotion(const XObjChr* player)
{
	return !IsEventScriptActive(&lbl_8025C400) && lbl_8025C400._8580 == 0 && fn_800B2E80(&player->mHang) && fn_800B2E44(&player->mJump)
	    && fn_800B2E18(&player->mLadder) && fn_800B2DE4(&player->mRope) && player->mPush.mState == 0 && fn_800B2DC0(&player->mTumble)
	    && fn_800B2D6C(&player->mCopter);
}

static inline bool TestOverlap(XObj* object, const Vec& point, f32 radius, f32 height, Vec& push, Vec& contact)
{
	const CVec from(point);
	const CVec to(point);
	return (object->vfFC(&from, &to, radius, height, &push, &contact, NULL, 0) & 3) == 3;
}

static inline void ClearSlopeMotion(XObjChr* player)
{
	player->_960C.Set(0.0f, 0.0f, 0.0f);
	player->_960C.mTarget.Set(0.0f, 0.0f, 0.0f);
	player->_963C.Set(0.0f, 0.0f, 0.0f);
}

enum ContactAction {
	CONTACT_NONE         = -1,
	CONTACT_STEP_LOW     = 1,
	CONTACT_STEP_MID     = 2,
	CONTACT_STEP_HIGH    = 3,
	CONTACT_GRAB_LEDGE   = 4,
	CONTACT_FINISH_HANG  = 5,
	CONTACT_RELEASE_HANG = 6,
	CONTACT_PUSH         = 9
};

static inline u32 ContactIcons(const XObj* object, u32 automaticIcons, u32 mask)
{
	const u32 flags = object->_8B0 == 0x80000000 ? automaticIcons : object->_8B0;
	return flags & mask;
}

/**
 * @note Address: 0x800AC660
 * @note Size: 0x54AC
 */
extern "C" void fn_800AC660(XObjChr* player, u32 frames, f32 strength, f32 angle)
{
	if (player->_980.mFlags & 0x80000000)
		return;

	CVec supportDelta(0.0f, 0.0f, 0.0f);
	const s32 support = player->mSupportIndices[0];
	if (CanFollowGroundSupport(player) && support >= 0 && support == player->mSupportIndices[1])
		supportDelta = SupportDelta(lbl_8025C400.GetObject(support));
	player->mSupportIndices[1] = support;
	player->mSupportIndices[0] = -1;

	CVec hangDelta(0.0f, 0.0f, 0.0f);
	XActHang& hang = player->mHang;
	if (hang.mState != 0 && hang.mTarget != NULL)
		hangDelta = SupportDelta(hang.mTarget);

	CVec ladderDelta(0.0f, 0.0f, 0.0f);
	XActLadder& ladder = player->mLadder;
	if (ladder.mState != 0 && ladder.mState != 2 && ladder.mState != 3 && ladder.mTarget != NULL) {
		if (ladder.mState == 1)
			ladderDelta.y = ladder.mTarget->mMoveTranslate.y - ladder.mTarget->_264.y;
		else
			ladderDelta = SupportDelta(ladder.mTarget);
	}

	CVec ropeDelta(0.0f, 0.0f, 0.0f);
	XActRope& rope = player->mRope;
	if (rope.mState != 0 && rope.mState != XActRope::MOUNT_FROM_TOP && rope.mTarget != NULL) {
		if (rope.mState == XActRope::MOUNT_FROM_BOTTOM || rope.mState == XActRope::MOUNT_FROM_LEDGE)
			ropeDelta.y = rope.mTarget->mMoveTranslate.y - rope.mTarget->_264.y;
		else
			ropeDelta = SupportDelta(rope.mTarget);
	}

	const u32 inputFrames = frames > 2 ? 2 : frames;
	const bool hasAngle   = __fpclassifyf(angle) != FP_NAN;
	f32 dx                = 0.0f;
	f32 dz                = 0.0f;
	if (hasAngle) {
		f32 travelAngle = Abs(angle);
		if (travelAngle > TWO_PI)
			travelAngle -= TWO_PI;
#if defined(VERSION_JP)
		const s32 speedPenalty = lbl_80635680;
#else
		const s32 speedPenalty = lbl_8065B268;
#endif
		f32 scale;
		if (speedPenalty >= 1) {
			scale = 1.0f - 0.15f * speedPenalty;
			if (scale < 0.7f)
				scale = 0.7f;
		} else {
			scale = fn_800A4574(player);
		}
		dx = inputFrames * (scale * ((strength * (f32)sin(travelAngle)) * player->_A40));
		dz = inputFrames * (scale * ((strength * (f32)cos(travelAngle)) * player->_A40));
	}
	CObjVec& inputMotion     = player->_988;
	CObjVec& position        = player->mMoveTranslate;
	CObjVec& rotation        = player->mMoveRotate;
	inputMotion.mTarget.x    = dx;
	inputMotion.mTarget.z    = dz;
	player->mLocomotionSpeed = inputMotion.mTarget.Length() / inputFrames;
	if (__fpclassifyf(player->_12DF8) != FP_NAN)
		player->mLocomotionSpeed = 2.8f * position.mSpeed.Length();

	const Vec previousRotation = rotation;
	if (hang.mState != 0) {
		if (hang.mState == XActHang::HANGING) {
			inputMotion.mSpeed.x = 0.0f;
			inputMotion.mSpeed.z = 0.0f;
			if (hang.mTarget != NULL && hang.mTarget->mFloors[hang.mTargetFloor].mId == 0) {
				const Vec pivot     = hang.mFloorAnchor;
				const f32 radius    = hang.mFloorDistance;
				const f32 arcFrames = (TWO_PI * radius) / (0.3f * strength);
				const f32 yaw       = rotation.y + inputFrames * ((TWO_PI / arcFrames) * hang.mMoveDirection);
				player->SetRotationY(WrapAngle(yaw), 0);
				const f32 offsetAngle = PI + yaw;
				inputMotion.x         = pivot.x + radius * (f32)sin(offsetAngle) - position.x;
				inputMotion.z         = pivot.z + radius * (f32)cos(offsetAngle) - position.z;
			} else {
				inputMotion.x = dx;
				inputMotion.z = dz;
			}
		} else {
			inputMotion.Set(0.0f, 0.0f, 0.0f);
			inputMotion.mTarget.Set(0.0f, 0.0f, 0.0f);
		}
	} else if (player->mPush.mState == 2) {
		inputMotion.mSpeed.x        = 0.0f;
		inputMotion.mSpeed.z        = 0.0f;
		const bool moveWhilePushing = player->mAnimId == 0x40 || player->mAnimId == 0x41;
		inputMotion.x               = moveWhilePushing ? dx : 0.0f;
		inputMotion.z               = moveWhilePushing ? dz : 0.0f;
	} else if (rope.mState != 0 || ladder.mState != 0) {
		const bool onRope       = rope.mState != 0;
		const XAction& climbing = onRope ? static_cast<const XAction&>(rope) : static_cast<const XAction&>(ladder);
		if (climbing.mState == 5) {
			inputMotion.mSpeed.x = 0.0f;
			inputMotion.mSpeed.z = 0.0f;
			inputMotion.x        = 0.0f;
			inputMotion.z        = 0.0f;
			s32 direction        = climbing.mMoveDirection;
			if (onRope && direction != 0)
				direction = direction > 0 ? 1 : -1;
			const f32 climbSpeed = onRope ? strength * inputFrames : strength;
			position.y += direction * climbSpeed;
			position.mTarget.y = position.y;
		} else {
			inputMotion.Set(0.0f, 0.0f, 0.0f);
			inputMotion.mTarget.Set(0.0f, 0.0f, 0.0f);
		}
	} else {
		f32 speed = 1.56f * (0.05f * inputFrames);
		if (!(lbl_8025C400.mStatus.mFlags & 0x100ULL)) {
			const f32 scale    = fn_800A4574(player);
			const f32 distance = GetVectorDistance(&inputMotion, &inputMotion.mTarget) / scale;
			if (distance >= 3.0f)
				speed *= Abs(distance - 8.0f) / 2.5f;
		}
		inputMotion.mSpeed.x = speed;
		inputMotion.mSpeed.z = speed;
	}
	inputMotion.Step(frames);

	if (hang.mState == 0 && ladder.mState == 0 && rope.mState == 0 && player->mPush.mState == 0 && player->mTumble.mState == 0) {
		const bool hasFacing = hasAngle && angle >= 0.0f;
		if (IsEventScriptActive(&lbl_8025C400)) {
			if (hasFacing)
				player->SetRotateY(angle, 12.0f * DEG2RAD);
		} else {
			const f32 facing = WrapAngle(rotation.y);
			f32 nextFacing   = WrapAngle(hasFacing ? angle : rotation.mTarget.y);
			f32 change       = Abs(nextFacing - facing);
			f32 turnSpeed    = DEG2RAD;
			if (!(change <= 0.5f * DEG2RAD)) {
				if (change >= TWO_PI)
					change -= TWO_PI;
				if (!(change <= PI))
					nextFacing += nextFacing < facing ? TWO_PI : -TWO_PI;
				const f32 turnRate = (lbl_8025C400.mStatus.mFlags & 0x400ULL)                                 ? 0.15f
				                   : (lbl_8025C400.mStatus.mFlags & 0x800ULL) || player->GetAttachment() != 2 ? 0.2f
				                                                                                              : 0.1f;
				turnSpeed          = turnRate * Abs(nextFacing - facing);
			}

			XActLift& lift = player->mLift;
			if (player->mAnimId == 0x895 && (lift.mState == 27 || lift.mState == 28 || lift.mState == 4)) {
				SetObjectXAndTarget(&inputMotion, 0.0f);
				SetObjectZAndTarget(&inputMotion, 0.0f);
				if (hasFacing)
					player->SetRotateY(angle, 0.25f * turnSpeed);
			} else if (GetHeldPadButtons(GetPadForPort(&lbl_8025C400, 0), PAD_BUTTON_A) && !(lbl_8025C400.mStatus.mFlags & 0x400ULL)
			           && player->mJump.mState == 0 && lift.mState == 4 && (fn_800D4F0C(&lift) || fn_800D4E30(&lift) || fn_800D4C78(&lift))
			           && player->mAnimId != 0x8AE && player->mAnimId != 0x8AF) {
				SetObjectXAndTarget(&inputMotion, 0.7f * inputMotion.x);
				SetObjectZAndTarget(&inputMotion, 0.7f * inputMotion.z);
				player->mLocomotionSpeed = fn_800A4574(player);
				s32 anim                 = 0x11;
				if (hasFacing) {
					const f32 offset = WrapAngle(rotation.y - WrapAngle(angle));
					if (offset < HALF_PI || offset >= 3.0f * HALF_PI)
						player->SetRotateY(angle, 0.25f * turnSpeed);
					if (!(player->mLocomotionSpeed <= 0.0f))
						anim = (!(offset <= HALF_PI) && !(offset >= 3.0f * HALF_PI)) ? 0x12A : 3;
				} else {
					fn_800B2ED8(&rotation, rotation);
				}
				player->SetAnim(anim, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			} else {
				if (hasFacing)
					player->SetRotateY(angle, turnSpeed);
				else
					rotation.mSpeed.y = turnSpeed;
				if (player->mAnimId == 0x12A)
					player->SetAnim(0x11, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			}
		}
	}

	position.y += ropeDelta.y + (ladderDelta.y + (supportDelta.y + hangDelta.y));
	CObjVec& slopeMotion = player->_960C;
	slopeMotion.Step(frames);

	Vec nextPosition = position;
	nextPosition.x += slopeMotion.x + (ropeDelta.x + (ladderDelta.x + (hangDelta.x + (0.3f * inputMotion.x + supportDelta.x))));
	nextPosition.z += slopeMotion.z + (ropeDelta.z + (ladderDelta.z + (hangDelta.z + (0.3f * inputMotion.z + supportDelta.z))));

	if (player->mPlug._D3C != 0) {
		if (AllowsExternalMotion(player)) {
			const CVec& pull  = player->mPlug.mCord.mPlayerPull;
			CVec total        = inputMotion + static_cast<const Vec&>(pull);
			total.y           = 0.0f;
			const f32 tension = pull.Length();
			if (!(tension <= 0.2f)) {
				nextPosition.x += 0.2f * (pull.x * frames);
				nextPosition.z += 0.2f * (pull.z * frames);
				if (!(tension <= 1.0f) && !(total.Length() <= 1.0f) && (player->mLift.mState == 0 || player->mLift.mState == 4)
				    && AllLocomotionActionsIdle(player)
				    && (player->mPopper.mState == 0 || player->mPopper.mState == 8 || player->mPopper.mState == 4)) {
					fn_8009F7D0(player, &position);
				}
			}
		}

		if (fn_800B2D08(&lbl_8025C400, 1)) {
			s32 plugJointPath[]     = { lbl_80660004, lbl_80660008 };
			const CVec plugPosition = fn_8007E7C8(&player->mPlug, 2, plugJointPath);
			if (GetVectorDistance(&position, &plugPosition) >= 34.0f && !IsEventScriptActive(&lbl_8025C400)) {
				fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), 0x37, 0xFF);
				fn_800B2BD0(&player->mPlug, TRUE);
				if (player->mLift.mState == 0 && ClimbAndPushIdle(player) && player->GetAttachment() != 1 && player->GetAttachment() != 2
				    && player->GetAttachment() != 3) {
					fn_800B2BB0(player, 7, FALSE);
				}
			}
		}
	}

	if (!(player->_158C4.Length() <= 0.0f) && AllowsExternalMotion(player)) {
		CVec impulse(player->_158C4);
		impulse.y  = 0.0f;
		CVec total = inputMotion + static_cast<const Vec&>(impulse);
		total.y    = 0.0f;
		nextPosition.x += 0.1f * (impulse.x * frames);
		nextPosition.z += 0.1f * (impulse.z * frames);
		if (!(impulse.Length() <= 1.0f) && !(total.Length() <= 1.0f) && player->mLift.mState == 0 && AllLocomotionActionsIdle(player)
		    && player->mPopper.mState == XActPopper::IDLE) {
			fn_8009F7D0(player, &position);
		}
	}

	XObjMap* map       = reinterpret_cast<XObjMap*>(lbl_8025C400.mPools[0].mObjects);
	Vec* floorTriangle = player->mFloorTriangle;
	XObjMapHit mapHit;
	const bool hasMapFloor = fn_800B2ABC(map, &nextPosition, &mapHit, floorTriangle);
	if (hasMapFloor) {
		player->_788 = mapHit.mTriangle;
		player->_78C = mapHit.mTrigon;
		player->_790 = mapHit.mHeight;
		position.x   = nextPosition.x;
		position.z   = nextPosition.z;
		CVec normal;
		fn_8018EE60(&floorTriangle[0], &floorTriangle[1], &floorTriangle[2], &normal);
		normal.Normalize();
		Vec down   = { 0.0f, -1.0f, 0.0f };
		Vec origin = { 0.0f, 0.0f, 0.0f };
		fn_8018E824(&down, &origin, &normal, &player->_963C);

		if (hang.mState == 0 && (player->mJump.mState == 0 || player->mJump.mState == 4) && (ladder.mState == 0 || ladder.mState == 11)
		    && (rope.mState == 0 || rope.mState == XActRope::LANDING)
		    && (player->mCopter.mState == XActCopter::IDLE || player->mCopter.mState == XActCopter::LAND
		        || player->mCopter.mState == XActCopter::LAND_ALT)) {
			CVec downhill = player->_963C;
			if (!(downhill.Length() <= 0.3f)) {
				const f32 vertical = Abs(downhill.y);
				downhill.y         = 0.0f;
				downhill.Normalize();
				PSVECScale(&downhill, &downhill, -vertical);
				f32 speed = 0.02f * downhill.Length();
				if (speed < 0.01f)
					speed = 0.01f;
				slopeMotion.mSpeed.Set(speed, speed, speed);
			} else {
				downhill.Set(0.0f, 0.0f, 0.0f);
			}
			slopeMotion.mTarget.Set(downhill);
		} else {
			slopeMotion.Set(0.0f, 0.0f, 0.0f);
			slopeMotion.mTarget.Set(0.0f, 0.0f, 0.0f);
		}
	}
	if (!hasMapFloor || !(player->_790 <= position.y + 1.0f)) {
		player->_788 = -1;
		player->_78C = -1;
		player->_790 = -1.0f;
		position.x   = nextPosition.x;
		position.z   = nextPosition.z;
		slopeMotion.Set(0.0f, 0.0f, 0.0f);
		slopeMotion.mTarget.Set(0.0f, 0.0f, 0.0f);
		player->_963C.Set(0.0f, 0.0f, 0.0f);
	}

	const XObjFloor& shape = player->mFloors[0];
	f32 radius             = player->mMoveScale.x * (shape._14[0] / 100.0f);
	const f32 height       = player->mMoveScale.y * (shape._14[1] / 100.0f + shape._04[1] / 100.0f);
	bool pushFloorTest     = false;
	if (fn_800D4D54(&player->mLift)) {
		s32 radiusJointPath[] = { lbl_8066000C, lbl_80660010 };
		Vec jointScale;
		HSD_JObjGetScale(GetJointByPath(player->mJObj, radiusJointPath, 2), &jointScale);
		radius += 2.5f * jointScale.x;
		pushFloorTest = player->mLift.mState == 22;
	}

	Mtx yawMatrix;
	PSMTXRotRad(yawMatrix, 'y', rotation.y);
	const Vec shapeCenter = { shape._04[0] / 100.0f, shape._04[1] / 100.0f, shape._04[2] / 100.0f };
	CVec rotatedCenter    = player->mMoveScale * shapeCenter;
	PSMTXMultVec(yawMatrix, &rotatedCenter, &rotatedCenter);
	nextPosition       = position;
	f32 floorTop       = player->_790;
	u32 collisionFlags = IsEventScriptActive(&lbl_8025C400) ? 0 : 2;
	u32 collision      = 0;
	s32 supportIndex   = -1;
	CVec push, contact;
	XObjDrawList& draw = lbl_8025C400.mDrawLists[0];
#if defined(VERSION_JP)
	s32& speedPenalty = lbl_80635680;
#else
	s32& speedPenalty = lbl_8065B268;
#endif
	speedPenalty = 0;

	if (!player->_146D8) {
		ClearSlopeMotion(player);
	} else {
		if (fn_800B2E80(&hang) || hang.mState == 9) {
			for (s32 i = 0; i < draw.mCount; ++i) {
				XObj* object = draw.mObjects[i];
				u64& flags   = object->mStatus.mFlags;
				if ((flags & 0x10001ULL) != 0x10001ULL || flags & 0x0004000000100000ULL || object->mId == player->mId)
					continue;
				if ((flags & 0x08000000ULL) && player->mPush.mState == 2 && player->mPush.mMoveDirection == 1
				    && (player->mSupportIndices[1] < 0 || object != lbl_8025C400.GetObject(player->mSupportIndices[1])))
					continue;
				if (fn_800B259C(&object->mMoveTranslate, &nextPosition) > 100.0f + (radius + object->_6F8))
					continue;

				bool hit  = false;
				s32 floor = 0;
				while (floor != -1) {
					nextPosition.x = position.x + rotatedCenter.x;
					nextPosition.z = position.z + rotatedCenter.z;
					const CVec from(nextPosition);
					const CVec to(nextPosition);
					const u32 result = object->vfFC(&from, &to, radius, height, &push, &contact, &floor, collisionFlags | 1);
					if (result & 1) {
						hit           = true;
						const f32 top = object->_6FC[object->_274];
						if (__fpclassifyf(top) != FP_NAN && position.y + 1.0f >= top) {
							if (top >= floorTop) {
								floorTop     = top;
								supportIndex = draw.mIndices[i];
							}
						} else if (!(flags & 0x0002000000000000ULL)) {
							if (pushFloorTest && (flags & 0x4000ULL))
								flags |= 0x10ULL;
							if ((player->_980.mFlags & 1) && fn_800B2E18(&ladder) && fn_800B2DE4(&rope)) {
								if (player->mPush.mState == 2 && player->mPush.mTarget != NULL)
									fn_800B2ED8(&position, player->_264);
								else {
									position.x = contact.x - rotatedCenter.x;
									position.z = contact.z - rotatedCenter.z;
								}
							}
							++speedPenalty;
						}
					}
					collision |= result;
				}
				if (!hit)
					flags &= ~0x0002000000000000ULL;
			}

			if (pushFloorTest) {
				for (s32 i = 0; i < draw.mCount; ++i) {
					XObj* object = draw.mObjects[i];
					u64& flags   = object->mStatus.mFlags;
					if (!(flags & 0x10ULL))
						continue;
					flags &= ~0x10ULL;
					s32 floor = 0;
					while (floor != -1) {
						if ((object->vfFC(&position, &position, radius, height, &push, &contact, &floor, 0) & 3) != 3)
							continue;
						const f32 top = object->_6FC[object->_274];
						if ((__fpclassifyf(top) == FP_NAN || !(position.y + 1.0f >= top))
						    && (position - static_cast<const Vec&>(contact)).Length() > 1.5f) {
							flags |= 0x0002000000000000ULL;
						}
					}
				}
			}
		} else if (hang.mState == XActHang::HANGING && hang.mTarget != NULL) {
			s32 handJointPath[]     = { lbl_80660014 };
			const Vec hand          = fn_8007E7C8(player, 1, handJointPath);
			const f32 reachYaw      = rotation.y + HALF_PI * -hang.mMoveDirection;
			const f32 reachX        = hand.x + 3.0f * (f32)sin(reachYaw);
			const f32 reachZ        = hand.z + 3.0f * (f32)cos(reachYaw);
			const Vec feetProbe     = { reachX - 2.5f * (f32)sin(rotation.y), position.y + 1.0f, reachZ - 2.5f * (f32)cos(rotation.y) };
			const Vec lowHandProbe  = { reachX, hand.y - 1.0f, reachZ };
			const Vec highHandProbe = { reachX, hand.y + 0.5f, reachZ };
			bool blocked            = false;
			bool hasHandhold        = false;
			for (s32 i = 0; i < draw.mCount; ++i) {
				XObj* object    = draw.mObjects[i];
				const u64 flags = object->mStatus.mFlags;
				if ((flags & 0x10001ULL) != 0x10001ULL || flags & 0x0004000000100000ULL || object->mId == player->mId
				    || object->GetPool() == 7 || object->GetPool() == 20)
					continue;
				const f32 range = 100.0f + (radius + object->_6F8);
				if (fn_800B259C(&object->mMoveTranslate, &feetProbe) <= range
				    && (TestOverlap(object, feetProbe, 0.5f, height, push, contact)
				        || TestOverlap(object, highHandProbe, 0.1f, 0.1f, push, contact))) {
					blocked = true;
					break;
				}
				if (fn_800B259C(&object->mMoveTranslate, &lowHandProbe) <= range
				    && TestOverlap(object, lowHandProbe, 0.5f, 0.5f, push, contact)) {
					hasHandhold = true;
				}
			}
			if (blocked || !hasHandhold) {
				fn_800B2ED8(&position, player->_264 + static_cast<const Vec&>(hangDelta));
				fn_800B2ED8(&rotation, previousRotation);
			}
		}

		if (player->mPush.mState == 2 && player->mPush.mMoveDirection != 0 && player->mPush.mTarget != NULL) {
			XObj* target       = player->mPush.mTarget;
			Vec targetPosition = target->mMoveTranslate;
			f32 pushYaw        = 0.0f;
			if (player->mPush.mMoveDirection == 1)
				pushYaw = rotation.y;
			else if (player->mPush.mMoveDirection == -1)
				pushYaw = PI + rotation.y;
			targetPosition.x += 2.5f * (0.4f * (f32)sin(pushYaw));
			targetPosition.z += 2.5f * (0.4f * (f32)cos(pushYaw));

			const XObjFloor& pushShape = target->mFloors[player->mPush.mTargetFloor];
			const Vec center           = { pushShape._04[0] / 100.0f, pushShape._04[1] / 100.0f, pushShape._04[2] / 100.0f };
			const Vec size             = { pushShape._14[0] / 100.0f, pushShape._14[1] / 100.0f, pushShape._14[2] / 100.0f };
			CVec offset                = target->mMoveScale * center;
			CVec extent                = target->mMoveScale * size;
			const f32 yaw              = target->mMoveRotate.y + DEG2RAD * pushShape._10;
			offset.y                   = 0.0f;
			if (pushShape.mId == 2) {
				const f32 factor = (2.0f / sqrtf(3.0f)) * 0.5f;
				extent.x *= factor;
				extent.y *= factor;
				extent.z *= factor;
			}

			Mtx transform, rotationMatrix, offsetMatrix, scaleMatrix;
			PSMTXTrans(transform, targetPosition.x, targetPosition.y, targetPosition.z);
			PSMTXRotRad(rotationMatrix, 'y', yaw);
			PSMTXTrans(offsetMatrix, offset.x, offset.y, offset.z);
			PSMTXScale(scaleMatrix, extent.x, extent.y, extent.z);
			PSMTXConcat(transform, rotationMatrix, transform);
			PSMTXConcat(transform, offsetMatrix, transform);
			PSMTXConcat(transform, scaleMatrix, transform);

			const f32 endOffset = extent.x / extent.z;
			Vec centerProbe     = { 0.0f, 0.0f, 0.0f };
			Vec nearProbe       = { 0.0f, 0.0f, -1.0f + endOffset };
			Vec farProbe        = { 0.0f, 0.0f, 1.0f - endOffset };
			PSMTXMultVec(transform, &centerProbe, &centerProbe);
			PSMTXMultVec(transform, &nearProbe, &nearProbe);
			PSMTXMultVec(transform, &farProbe, &farProbe);

			for (s32 i = 0; i < draw.mCount; ++i) {
				XObj* object    = draw.mObjects[i];
				const u64 flags = object->mStatus.mFlags;
				if ((flags & 0x10001ULL) != 0x10001ULL || (flags & 0x08000000ULL)
				    || ((flags & 0x0004000000100000ULL) && !(flags & 0x4000ULL)) || object == player || object->mId == target->mId
				    || object->GetPool() == 7 || object->GetPool() == 20) {
					continue;
				}
				if (fn_800B259C(&object->mMoveTranslate, &centerProbe) > 100.0f + (extent.x + object->_6F8))
					continue;
				const Vec probes[] = { centerProbe, nearProbe, farProbe };
				const s32 count    = extent.z / extent.x <= 8.0f ? 1 : 3;
				bool blocked       = false;
				for (s32 probe = 0; probe < count; ++probe) {
					if (!TestOverlap(object, probes[probe], extent.x, 2.0f * extent.y, push, contact))
						continue;
					const f32 top = object->_6FC[object->_274];
					if (Abs(centerProbe.y - top) <= 1.0f && !(object->mStatus.mFlags & 0x4000ULL)) {
						target->SetTranslateY(top, 0);
					} else {
						blocked = true;
						break;
					}
				}
				if (blocked) {
					fn_800B2ED8(&position, player->_264);
					fn_800B2ED8(&rotation, previousRotation);
					break;
				}
			}
		} else if (rope.mState == XActRope::CLIMBING && rope.mMoveDirection == XActRope::SLIDE_DOWN && rope.mTarget != NULL) {
			s32 ropeJointPath[] = { lbl_80660018 };
			const CVec base     = fn_8007E7C8(player, 1, ropeJointPath);
			const Vec probe     = { base.x, position.y + 9.0f, base.z };
			if (!TestOverlap(rope.mTarget, probe, 0.5f, 0.5f, push, contact)) {
				fn_800B2ED8(&position, player->_264 + static_cast<const Vec&>(hangDelta));
				fn_800B2ED8(&rotation, previousRotation);
			}
		}
	}

	const bool nearFloor   = position.y + 1.0f >= floorTop || collision == 0;
	player->mSupportObject = supportIndex >= 0 ? lbl_8025C400.GetObject(supportIndex) : map;
	if (Abs(position.y - floorTop) <= 1.0f && supportIndex >= 0)
		player->mSupportIndices[0] = supportIndex;
	if (!(floorTop <= player->_790)) {
		player->_790 = floorTop;
		ClearSlopeMotion(player);
	}

	if (player->_146D8) {
		XActLift& lift          = player->mLift;
		const s32 copter        = player->mCopter.mState;
		const bool normalPopper = player->mPopper.mState == 0 || player->mPopper.mState == 8 || player->mPopper.mState == 4;
		const f32 ground        = player->_790;
		if (position.y == ground) {
			position.mTarget.y = ground;
			position.mSpeed.y  = 0.0f;
		} else if (!(position.y <= ground) && fn_800B2E80(&hang) && fn_800B2E44(&player->mJump) && fn_800B2E18(&ladder)
		           && fn_800B2DE4(&rope) && fn_800B2DC0(&player->mTumble) && fn_800B2D6C(&player->mCopter) && (player->_980.mFlags & 2)) {
			position.mTarget.y = ground;
			const bool softDescent
			    = copter == XActCopter::DESCEND || copter == XActCopter::DESCEND_ANIM_38 || copter == XActCopter::DESCEND_ANIM_1A;
			const f32 acceleration = softDescent ? fn_800B2340() : 0.15f;
			const f32 maxSpeed     = softDescent ? fn_800B22F8() : 10.0f;
			f32 speed              = acceleration + position.mSpeed.y;
			if (!(speed <= maxSpeed))
				speed = maxSpeed;
			position.mSpeed.y = speed;

			const f32 drop = position.y - ground;
			if (!(speed <= 0.1f) && !(drop <= 1.0f) && player->mSupportIndices[0] < 0 && (lift.mState == 0 || lift.mState == 4)
			    && hang.mState == 0 && player->mJump.mState == 0 && ladder.mState == 0 && rope.mState == 0 && player->mTumble.mState == 0
			    && (copter == XActCopter::IDLE || copter == XActCopter::GLIDE) && normalPopper && player->mRadar.mState == XActRadar::IDLE
			    && player->mAttachmentRequest < 0) {
				if (copter == XActCopter::GLIDE) {
					position.mSpeed.y = 0.0f;
				} else {
					if (player->mMenu.IsOpen())
						fn_80097284(&player->mMenu, -1);
					if (player->mPush.mState != 0)
						fn_800C5A00(&player->mPush);

					if (player->GetAttachment() == 1) {
						player->mCopter.mState = XActCopter::DESCEND;
						position.mSpeed.y      = 0.0f;
					} else {
						XObj* ledge = NULL;
						if (player->mSupportIndices[1] >= 0) {
							XObj* support       = lbl_8025C400.GetObject(player->mSupportIndices[1]);
							const s32 dropLimit = (support->mStatus.mFlags & 0x0000002000000000ULL) ? support->_25C : 12;
							if (!(drop > 0.5f + dropLimit))
								ledge = support;
						}
						if (ledge != NULL && (ledge->mStatus.mFlags & 0x0000000200000000ULL)) {
							if (__fpclassifyf(player->_12DF8) == FP_NAN) {
								if (IsEventScriptActive(&lbl_8025C400) || player->mSuitChangeStep) {
									fn_800B2ED8(&position, player->_264);
									position.mSpeed.y          = 0.0f;
									player->mSupportIndices[0] = player->mSupportIndices[1];
								} else if (player->mAnimId == 4 || player->mAnimId == 0xD || player->mAnimId == 0x898
								           || player->mAnimId == 0x819 || player->GetAttachment() == 2 || player->GetAttachment() == 3
								           || lift.mState != 0) {
									player->mHang.SetState(4, ledge);
								} else {
									if (ledge->mStatus.mFlags & 0x0000000800000000ULL)
										player->mLadder.SetState(XActLadder::MOUNT_FROM_LEDGE, ledge);
									else if (ledge->mStatus.mFlags & 0x0000001000000000ULL)
										player->mRope.SetState(XActRope::MOUNT_FROM_LEDGE, ledge);
									else
										player->mHang.SetState(3, ledge);
								}
							}
						} else {
							player->mJump.mState = XActJump::FALLING;
							position.mSpeed.y    = 0.0f;
						}
					}
				}
			}
		} else if (!(position.y >= ground) && nearFloor) {
			position.mTarget.y = ground;
			if (rope.mState == XActRope::CLIMBING || ladder.mState == 5) {
				position.y        = ground;
				position.mSpeed.y = 0.0f;
			} else {
				f32 speed         = 0.2f + position.mSpeed.y;
				position.mSpeed.y = speed <= 5.0f ? speed : 5.0f;
			}
		} else {
			position.mSpeed.y = 0.0f;
		}
	}

	if (lbl_8025C400._8580 == 0 && !(lbl_8025C400.mStatus.mFlags & 0x100ULL) && AllLocomotionActionsIdle(player)
	    && (player->mLift.mState == 0 || player->mLift.mState == 4)
	    && (player->mPopper.mState == 0 || player->mPopper.mState == 8 || player->mPopper.mState == 4)) {
		const f32 scale    = fn_800A4574(player);
		const f32 distance = GetVectorDistance(&inputMotion, &inputMotion.mTarget) / scale;
		if (distance >= 3.0f) {
			fn_8009F7D0(player, &position);
			if (distance >= 5.0f && !fn_8001E6C8(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), 0x1B))
				fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), 0x1B, 0xFF);
		}
	}

	nextPosition.x          = position.x + rotatedCenter.x + (0.5f * radius) * (f32)sin(rotation.y);
	nextPosition.z          = position.z + rotatedCenter.z + (0.5f * radius) * (f32)cos(rotation.y);
	nextPosition.y          = position.y;
	const f32 contactRadius = 0.9f * radius;
	player->_9CC            = -1;
	player->mFlaggedContact = -1;
	player->mScriptContact  = -1;
	f32 contactTop          = NAN;
	f32 flaggedTop          = NAN;
	for (s32 i = 0; i < lbl_8025C400.mObjectCount; ++i) {
		XObj* object = lbl_8025C400.GetObject(i);
		u64& flags   = object->mStatus.mFlags;
		if ((flags & 0x10001ULL) != 0x10001ULL || flags & 0x0006000000000000ULL || object->mId == player->mId)
			continue;
		if (fn_800B259C(&object->mMoveTranslate, &nextPosition) > 100.0f + (contactRadius + object->_6F8))
			continue;

		const CVec from(nextPosition);
		const CVec to(nextPosition);
		if ((object->vfFC(&from, &to, contactRadius, height, &push, &contact, NULL, collisionFlags) & 3) != 3) {
			flags &= ~0x8000000000000000ULL;
			continue;
		}
		fn_8008C7CC(object);
		if (player->_9CC < 0 || __fpclassifyf(contactTop) == FP_NAN || !(object->_780 <= contactTop)) {
			player->_9CC = i;
			contactTop   = object->_780;
			if (object->vf128() != NULL
			    && (!(flags & 0x20ULL) || (fn_800D4FE8(&player->mLift) && player->_9CC != player->mSupportIndices[0]))) {
				player->mScriptContact = i;
			}
		} else if (player->mScriptContact < 0 && object->vf128() != NULL
		           && (!(flags & 0x20ULL) || (fn_800D4FE8(&player->mLift) && player->mScriptContact != player->mSupportIndices[0]))) {
			player->mScriptContact = i;
		}
		if ((player->mFlaggedContact < 0 || __fpclassifyf(flaggedTop) == FP_NAN || !(object->_780 <= flaggedTop))
		    && (flags & 0x000000FF00000000ULL)) {
			player->mFlaggedContact = i;
			flaggedTop              = object->_780;
		}
	}

	if (player->mSupportIndices[0] >= 0 && player->_9CC < 0) {
		player->_9CC = player->mSupportIndices[0];
		if (lbl_8025C400.GetObject(player->_9CC)->mStatus.mFlags & 0x000000FF00000000ULL)
			player->mFlaggedContact = player->_9CC;
	}

	player->mCarryContactPlacement = -1;
	if ((player->_9CC < 0 || player->_9CC == player->mSupportIndices[0])
	    && (player->mScriptContact < 0 || player->mScriptContact == player->mSupportIndices[0]) && player->mLift.mState == 4
	    && fn_800D4FE8(&player->mLift)) {
		const XObjPool& pool = lbl_8025C400.mPools[9];
		for (s32 i = 0; i < pool.mUsed; ++i) {
			XObj* object = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
			if ((object->mStatus.mFlags & 0x10021ULL) != 0x10021ULL || object->vf128() == NULL
			    || GetVectorDistance(&object->mMoveTranslate, &position) >= 18.0f)
				continue;
			const f32 approach = WrapAngle(fn_800B20CC(&object->mMoveTranslate, &position) - object->mMoveRotate.y);
			if (approach < 30.0f * DEG2RAD || approach > 330.0f * DEG2RAD || (approach > 60.0f * DEG2RAD && approach < 120.0f * DEG2RAD)
			    || (approach > 150.0f * DEG2RAD && approach < 210.0f * DEG2RAD)
			    || (approach > 240.0f * DEG2RAD && approach < 300.0f * DEG2RAD)) {
				player->mCarryContactPlacement = object->mCoord._00 - GetStagePlacementByIndex(0);
				break;
			}
		}
	}

	XObjChrLook& look = player->mLook;
	look._30          = look.mFade > 0.0f ? 1 : 0;
	look.mActive      = FALSE;

	XObj* actionTarget   = NULL;
	ContactAction action = CONTACT_NONE;
	u32 options          = 0;
	u32 icons            = 0;
	XActLift& lift       = player->mLift;
#if defined(VERSION_JP)
	const bool alternateContact = (lbl_8025C400.mStatus.mFlags & 0x0000080000000000ULL) != 0;
#endif
	if (!IsEventScriptActive(&lbl_8025C400) && !(lbl_8025C400.mStatus.mFlags & 0x500ULL) && player->mAttachmentRequest < 0
	    && (lift.mState == 0 || (lift.mState == 4 && !fn_800D4D54(&lift))) && AllLocomotionActionsIdle(player)
	    && player->mPopper.mState == XActPopper::IDLE) {
		const s32 scriptContact = player->mScriptContact;
		if (scriptContact >= 0) {
			XObj* object    = lbl_8025C400.GetObject(scriptContact);
			const u64 flags = object->mStatus.mFlags;
			if (scriptContact != player->mSupportIndices[0]) {
				if (!(player->mContactPromptDisabled && (flags & 0x10ULL))) {
					if (flags & 0x0000000100000000ULL)
						options |= 4;
					else if (flags & 0x0000010000000000ULL)
						options |= 1;
				}
				if ((flags & 0x20ULL) && fn_800D4FE8(&lift) && fn_8009FC60(player, object))
					options |= 0x80;
			} else if (player->_9CC == scriptContact && !player->mContactPromptDisabled && (flags & 0x0000010000000000ULL)
			           && !(flags & 0x0000100000000000ULL)) {
				options |= 1;
			}
		}

		const s32 flaggedContact = player->mFlaggedContact;
		if (flaggedContact >= 0) {
			XObj* object         = lbl_8025C400.GetObject(flaggedContact);
			const u64 flags      = object->mStatus.mFlags;
			const bool onContact = flaggedContact == player->mSupportIndices[0];
			if (!onContact && flags & 0x0000000100000000ULL)
				options |= 4;
			if (!onContact && flags & 0x0000008000000000ULL && (lift.mState == 0 || (lift.mState == 4 && fn_800D4FE8(&lift)))) {
				options |= 2;
#if defined(VERSION_JP)
				if (alternateContact) {
					action       = CONTACT_PUSH;
					actionTarget = object;
				}
#endif
			}

			if (flags & 0x0000000200000000ULL) {
				const f32 gap = Abs(object->_780 - position.y);
				if (gap != 0.0f) {
					const bool grabHeight = gap >= 12.0f && gap <= 12.5f;
					if (!grabHeight || lift.mState == 0
					    || (lift.mState == 4 && !fn_800D4F0C(&lift) && !fn_800D4E30(&lift) && !fn_800D4D54(&lift) && !fn_800D4C78(&lift))) {
#if defined(VERSION_JP)
						if (alternateContact)
							options |= 8;
						else
#endif
						    if (grabHeight) {
							action       = CONTACT_GRAB_LEDGE;
							actionTarget = object;
						} else if (gap > 1.0f && gap <= 12.5f) {
							action       = gap <= 4.0f ? CONTACT_STEP_LOW : gap <= 8.0f ? CONTACT_STEP_MID : CONTACT_STEP_HIGH;
							actionTarget = object;
						}
					}
				}
			} else if ((flags & 0x0000000800000000ULL) && object->_784 == 0) {
				if (onContact) {
					const f32 offset = WrapAngle(rotation.y - object->mMoveRotate.y);
					if (offset <= HALF_PI || offset >= 3.0f * HALF_PI)
						options |= 0x10;
				} else if (!(object->_780 <= player->_77C) && fn_800B1E0C(&ladder, &position, object)) {
					options |= 0x10;
				}
			} else if (!(flags & 0x0000000800000000ULL) && (flags & 0x0000001000000000ULL) && object->_784 == 0) {
				if (onContact) {
					const f32 offset = WrapAngle(rotation.y - object->mMoveRotate.y);
					if (offset <= HALF_PI || offset >= 3.0f * HALF_PI)
						options |= 0x20;
				} else if (!(object->_780 <= player->_77C)) {
					options |= 0x20;
				}
			}

			if ((flags & 0x20ULL) && fn_800D4FE8(&lift) && !onContact && fn_8009FC60(player, object))
				options |= 0x80;
			if (player->mPendingContact != NULL)
				player->_9CC = player->mFlaggedContact;
		}

		if (player->mCarryContactPlacement >= 0)
			options |= 0x80;
		if (options == 0 && player->_9CC >= 0
		    && (player->mProbeContact != player->_9CC || player->mProbeFloor != lbl_8025C400.GetObject(player->_9CC)->_784)
		    && scriptContact >= 0
		    && (player->mProbeContact != scriptContact || player->mProbeFloor != lbl_8025C400.GetObject(scriptContact)->_784)) {
			player->mProbeContact    = -1;
			player->mContactDistance = 2.0f;
		}
		if (scriptContact >= 0)
			icons |= ContactIcons(lbl_8025C400.GetObject(scriptContact), options, 0xFF);
		if (player->_9CC >= 0)
			icons |= ContactIcons(lbl_8025C400.GetObject(player->_9CC), options, 0xFE);
		if (player->mCarryContactPlacement >= 0)
			icons |= ContactIcons(lbl_8025C400.GetObject(player->mCarryContactPlacement), options, 0x80);
	}

	if (icons != 0) {
		look.mActive = TRUE;
		if (icons & 0x80) {
#if defined(VERSION_JP)
			look.mMode = 0x6F;
#else
			look.mMode = 0x71;
#endif
			look.mTarget.x = 0.0f;
			look.mTarget.y = 0.0f;
			look.mTarget.z = 0.0f;
		} else {
#if defined(VERSION_JP)
			look.mMode = 0x6E;
#else
			look.mMode = 0x70;
#endif
			look.mTarget.x = 0.0f;
			look.mTarget.y = 0.0f;
			look.mTarget.z = -30.0f * DEG2RAD;
		}
		u32 count = 0;
		for (u32 bit = 1; bit <= 0x80; bit <<= 1) {
			if (icons & bit)
				++count;
		}
		if (count > look._30)
			look._30 = count;
	} else if (hang.mState == XActHang::HANGING && !(player->mStickMagnitude <= 0.0f) && hang.mTarget != NULL) {
		const CCamera* camera = reinterpret_cast<const CCamera*>(lbl_8025C400.mCamera);
		const f32 offset      = WrapAngle(player->mStickAngle + camera->mAngle.y - rotation.y);
		if ((offset < 30.0f * DEG2RAD || !(offset <= 330.0f * DEG2RAD)) && (hang.mTarget->mStatus.mFlags & 0x0000000400000000ULL)) {
			actionTarget = hang.mTarget;
			action       = CONTACT_FINISH_HANG;
		}
		if (!(offset <= 150.0f * DEG2RAD) && !(offset >= 210.0f * DEG2RAD)
#if defined(VERSION_JP)
		    && !alternateContact
#endif
		) {
			actionTarget = hang.mTarget;
			action       = CONTACT_RELEASE_HANG;
		}
	}

	if (player->_146D8 && !(lbl_8025C400.mStatus.mFlags & 0x20ULL) && (u32)player->GetAttachment() < 9) {
		const CPadOne* pad = reinterpret_cast<const CPadOne*>(player->mPad);
		f32 stick          = fn_800B1C5C(pad);
		if (stick == 0.0f && player->mProbeContact >= 0)
			stick = 0.8f;
		if (actionTarget != NULL && !(actionTarget->mStatus.mFlags & 0x0002000000000000ULL) && !GetHeldPadButtons(pad, PAD_BUTTON_B)
		    && !(stick <= 0.0f)) {
			const f32 needed = FRAME_RATE * fn_800B1C14(NULL);
			if (actionTarget == player->mPendingContact) {
				const f32 configuredSpeed = fn_800B1BCC(NULL);
				player->mContactProgress += frames * (configuredSpeed <= 0.0f ? stick : configuredSpeed);
				const f32 slowLimit = fn_800B1B84(NULL);
				if (!(slowLimit <= 0.0f) && stick <= 0.7f && !(player->mContactProgress <= needed * slowLimit))
					player->mContactProgress = needed * slowLimit;
			} else {
				player->mPendingContact  = actionTarget;
				player->mContactProgress = 0.0f;
			}

			if (!(player->mContactProgress >= needed))
				return;
			switch (action) {
			case CONTACT_STEP_LOW:
				player->mJump.SetState(XActJump::LOW_STEP_START, lbl_8025C400.GetObject(player->_9CC));
				break;
			case CONTACT_STEP_MID:
				player->mJump.SetState(XActJump::MID_STEP_START, lbl_8025C400.GetObject(player->_9CC));
				break;
			case CONTACT_STEP_HIGH:
				player->mJump.SetState(XActJump::HIGH_STEP_START, lbl_8025C400.GetObject(player->_9CC));
				break;
			case CONTACT_GRAB_LEDGE:
			case CONTACT_FINISH_HANG:
			case CONTACT_RELEASE_HANG:
			case CONTACT_PUSH:
				if (lift.mState == 4 && fn_800D4FE8(&lift))
					fn_800B21EC(player);
				switch (action) {
				case CONTACT_GRAB_LEDGE:
					hang.SetState(1, lbl_8025C400.GetObject(player->_9CC));
					break;
				case CONTACT_FINISH_HANG:
					fn_800CDBA8(&hang);
					fn_800BADAC(player);
					break;
				case CONTACT_RELEASE_HANG:
					hang.mState = XActHang::DROP;
					fn_800BADAC(player);
					break;
				case CONTACT_PUSH:
					fn_800BADAC(player);
					player->mPush.SetState(XActPush::GRABBING, lbl_8025C400.GetObject(player->_9CC));
					player->mPush._24 = XActPush::STOP_TRACKING;
					break;
				}
				break;
			}
		}
	}
	player->mPendingContact  = NULL;
	player->mContactProgress = 0.0f;
}
