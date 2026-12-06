#include "game/xact.h"
#include "game/cgame.h"
#include "game/cpad.h"
#include "game/cparticle.h"
#include "game/csound.h"
#include "game/gmath.h"
#include "game/inventory.h"
#include "game/xchr.h"
#include "game/xobjflags.h"
#include <sysdolphin/aobj.h>

extern "C" {
u32 CheckStageFlag(s32 stage, u32 mask);
f32 fn_8008DF34(XObj* object, const Vec* position, s32 floor, BOOL approach, Vec* edge, Vec* normal);
CVec fn_800C35F0(const XObjChr* player);
void fn_800C9D54(XActJump* action, f32 strength);
void PSMTXRotRad(Mtx matrix, char axis, f32 angle);

#if defined(VERSION_JP)
extern s32 lbl_80635690;
#else
extern s32 lbl_8065B278;
#endif
}

struct StepAnimation {
	s32 primary;
	s32 alternate;
	s32 alternate2;

	bool IsPlaying(s32 anim) const { return anim == primary || anim == alternate || anim == alternate2; }
};

static inline StepAnimation GetStepAnimation(s32 state)
{
	switch (state) {
	case XActJump::LOW_STEP_START: {
		const StepAnimation anim = { 0x5A, 0x10F, 0x115 };
		return anim;
	}
	case XActJump::LOW_STEP_RISE: {
		const StepAnimation anim = { 0x5B, 0x110, 0x116 };
		return anim;
	}
	case XActJump::LOW_STEP_FINISH: {
		const StepAnimation anim = { 0x5C, 0x111, 0x117 };
		return anim;
	}
	case XActJump::MID_STEP_START: {
		const StepAnimation anim = { 0x60, 0x112, 0x118 };
		return anim;
	}
	case XActJump::MID_STEP_RISE: {
		const StepAnimation anim = { 0x61, 0x113, 0x119 };
		return anim;
	}
	case XActJump::MID_STEP_FINISH: {
		const StepAnimation anim = { 0x62, 0x114, 0x11A };
		return anim;
	}
	case XActJump::HIGH_STEP_START: {
		const StepAnimation anim = { 0x63, 0x11B, 0x11E };
		return anim;
	}
	case XActJump::HIGH_STEP_RISE: {
		const StepAnimation anim = { 0x64, 0x11C, 0x11F };
		return anim;
	}
	case XActJump::HIGH_STEP_FINISH: {
		const StepAnimation anim = { 0x65, 0x11D, 0x120 };
		return anim;
	}
	default: {
		const StepAnimation anim = { -1, -1, -1 };
		return anim;
	}
	}
}

static inline void SetJumpAnimation(XObjChr* player, s32 id, f32 blend)
{
	player->SetAnim(id, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, blend, 10.0f);
}

static inline bool JumpAnimationFinished(const HSD_AObj* animation)
{
	return (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) != 0;
}

static inline void StandAfterJump(XActJump* action)
{
	XObjChr* player = action->mOwner;
	SetJumpAnimation(player, 0x11, 0.0f);
	player->_A2C   = 3;
	action->mState = XActJump::IDLE;
}

static inline void LandAfterFall(XActJump* action)
{
	XObjChr* const& player = action->mOwner;
	if (player->mLift.mState == 0x13) {
		action->mState = XActJump::IDLE;
		return;
	}

	const f32 fallDistance = player->mFallDistance;
	if (fallDistance > 30.0f) {
		SetJumpAnimation(player, 0x8E, 1.0f);
		action->mState = XActJump::HARD_LANDING;
		fn_800C9D54(action, player->mFallDistance);
		player->vf12C(1, 255, 0, 0, 0.0f);
		player->vf12C(1, 0, 0, 0, 0.3f);
		fn_80023EE0(reinterpret_cast<CScrnColor*>(lbl_8025C400.mHitFlashColor), 255, 0, 0, 0, 100, 100, 200, 0, 0.3f);
	} else if (fallDistance > 11.5f) {
		SetJumpAnimation(player, 0x1E, 1.0f);
		action->mState = XActJump::MEDIUM_LANDING;
		if (player->mFallDistance > 12.5f)
			reinterpret_cast<CParticle*>(lbl_8025C400.mParticle)->Create(0x10006, 0, player->mJObj, FALSE);
	} else if (fallDistance > 7.5f) {
		SetJumpAnimation(player, 0x1F, 1.0f);
		action->mState = XActJump::LIGHT_LANDING;
	} else {
		SetJumpAnimation(player, 0x20, 1.0f);
		action->mState = XActJump::SHORT_LANDING;
	}
}

static inline void ReleaseCarriedItem(XActLift& lift)
{
	const XObj* target = lift.mTarget;
	if (target == NULL || !(target->mStatus.mFlags & 0x0000400000000000ULL) || target->GetPool() != 8 || target->GetObjFlags() != 22
	    || lift._24 == 15)
		return;

	XObjChr* owner = lift.mOwner;
	if (owner->mAnimId == 0x8B1 || owner->mAnimId == 0x8B3)
		SetJumpAnimation(owner, 0x8B2, 0.0f);
	else if (owner->mAnimId == 11)
		SetJumpAnimation(owner, 8, 0.0f);

	lift.mState              = 0;
	lift.mOwner->mAttachment = 0;
	lift.mTarget->mStatus.mFlags &= ~0x0200000000000000ULL;
	lift.mTarget->SetAnim(7, TRUE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
	lift._24 = 20;

	XObjFlags* item = static_cast<XObjFlags*>(lift.mTarget);
	SetOrAddInventoryItemCount(&lift.mOwner->mParams.mInventory, item->GetObjFlags(), 1, TRUE);
	item->SetFlag();
	fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), 0x39, 255);
}

static inline void ResetPlugForStep(XObjChr* player)
{
	if (!CheckStageFlag(lbl_8025C400.mStage, 1) || player->mPlug._D3C == 0)
		return;

	XObjPlug& plug = player->mPlug;
	plug._D3C      = 0;
#if defined(VERSION_JP)
	s32* jointPath = &lbl_80635690;
#else
	s32* jointPath = &lbl_8065B278;
#endif
	HSD_JObjSetRotationX(GetJointByPath(plug.mJObj, jointPath, 1), 0.0f);
	fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), 0x37, 255);
}

static inline void AdvanceStep(XActJump* action, u32 frames)
{
	XObjChr* const& player = action->mOwner;
	action->mStepPhase += action->mStepRate * frames;
	if (action->mStepPhase > HALF_PI)
		action->mStepPhase = HALF_PI;

	const f32 rise = action->mStepHeight * (f32)sin(action->mStepPhase);
	player->SetTranslateY(action->mStepPosition.y + rise, 0);
	const f32 yaw = HSD_JObjGetRotationY(player->mJObj);
	const f32 dx  = action->mStepForward * (action->mStepRate * (f32)sin(yaw));
	const f32 dz  = action->mStepForward * (action->mStepRate * (f32)cos(yaw));
	action->mStepPosition.x += dx;
	player->SetTranslateX(action->mStepPosition.x, 0);
	action->mStepPosition.z += dz;
	player->SetTranslateZ(action->mStepPosition.z, 0);
}

/**
 * @note Address: 0x800CA0B4
 * @note Size: 0x1D00
 */
extern "C" void fn_800CA0B4(XActJump* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame)
{
	XObjChr* const& player = action->mOwner;
	CSound* sound          = reinterpret_cast<CSound*>(&lbl_8025C400.mSound);
	CParticle* particles   = reinterpret_cast<CParticle*>(lbl_8025C400.mParticle);
	bool skipLanding       = false;

	if (lbl_8025C400._5D080 == NULL) {
		CPad pad(0);
		const f32 x     = pad.mPad->mStickX;
		const f32 y     = pad.mPad->mStickY;
		const f32 stick = sqrtf(x * x + y * y);
		if (stick > 0.0f) {
			switch (action->mState) {
			case XActJump::MEDIUM_LANDING:
			case XActJump::LIGHT_LANDING:
				skipLanding = frame > 3.0f;
				break;
			case XActJump::SHORT_LANDING:
				skipLanding = frame > 1.0f;
				break;
			case XActJump::LOW_STEP_FINISH:
			case XActJump::MID_STEP_FINISH:
			case XActJump::HIGH_STEP_FINISH:
				player->SetAnimRate(1.0f + 2.0f * (frame / endFrame * stick), 0x5A0);
				break;
			}
		}
	}

	switch (action->mState) {
	case XActJump::START_FALL:
		if (anim != 0x1C) {
			SetJumpAnimation(player, 0x1C, 0.0f);
			return;
		}
		if (!JumpAnimationFinished(animation))
			return;
		action->mState = XActJump::FALLING;
		// Fall through.

	case XActJump::FALLING:
	case XActJump::FALL_FROM_LEDGE:
	case XActJump::FALL_FROM_STEP: {
		const f32 clearance = player->_146D8 ? player->mMoveTranslate.y - player->_790 : 0.0f;
		if (clearance <= 0.0f || (clearance <= 1.0f && fn_800C35F0(player).Length() > 0.5f)) {
			LandAfterFall(action);
		} else if (player->mLift.mState != 0x13) {
			if (action->mState == XActJump::FALL_FROM_LEDGE) {
				if (anim != 0x7C)
					SetJumpAnimation(player, 0x7C, 0.0f);
			} else if (anim != 0x1D && anim != 0x93) {
				SetJumpAnimation(player, 0x1D, 0.0f);
			}
		}
		return;
	}

	case XActJump::MEDIUM_LANDING:
		if (player->mLift.mState == 0x13)
			action->mState = XActJump::IDLE;
		else if (JumpAnimationFinished(animation) || skipLanding)
			StandAfterJump(action);
		return;

	case XActJump::HARD_LANDING:
		if (player->mLift.mState == 0x13) {
			action->mState = XActJump::IDLE;
		} else if (JumpAnimationFinished(animation)) {
			SetJumpAnimation(player, 0x8F, 1.0f);
			action->mState = XActJump::STUNNED;
			particles->Create(0x10015, 0, player->mJObj, TRUE);
			fn_8001E904(sound, 0x1A, 255);
			fn_8001E904(sound, 0x36, 255);
		}
		return;

	case XActJump::STUNNED: {
		if (player->mLift.mState == 0x13) {
			action->mState = XActJump::IDLE;
			return;
		}
		action->mStrength -= frames;
		if (action->mStrength <= 0.0f) {
			s32 recoveryAnim   = 0x90;
			const f32 strength = action->mTargetStrength;
			if (strength >= 50.0f)
				recoveryAnim = 0x9A;
			else if (strength >= 45.0f && lbl_8025C400._5D080 == NULL && player->mLift.mState != 0)
				ReleaseCarriedItem(player->mLift);

			SetJumpAnimation(player, recoveryAnim, 1.0f);
			action->mState = XActJump::RECOVERING;
			particles->Kill(0x15);
			fn_8001E660(sound, 0x36);
		} else if (!fn_8001E6C8(sound, 0x36)) {
			fn_8001E904(sound, 0x36, 255);
		}
		return;
	}

	case XActJump::RECOVERING:
		if (player->mLift.mState == 0x13)
			action->mState = XActJump::IDLE;
		else if (JumpAnimationFinished(animation))
			StandAfterJump(action);
		return;

	case XActJump::LOW_STEP_START:
	case XActJump::MID_STEP_START:
	case XActJump::HIGH_STEP_START: {
		const s32 state          = action->mState;
		const StepAnimation step = GetStepAnimation(state);
		if (!step.IsPlaying(anim)) {
			// The contact that starts this action supplies the target floor.
			action->mStepTargetY = action->mTarget->_780;
			if (action->mStepTargetY <= player->mMoveTranslate.y) {
				action->mState = XActJump::IDLE;
			} else if (action->mTarget != NULL) {
				const f32 yaw = fn_8008DF34(action->mTarget, &player->mMoveTranslate, action->mTargetFloor, FALSE, NULL, NULL);
				if (__fpclassifyf(yaw) == FP_NAN) {
					action->mState  = XActJump::IDLE;
					action->mTarget = NULL;
				} else {
					fn_800BADAC(player);
					SetJumpAnimation(player, step.primary, 1.0f);
					player->SetRotationY(yaw, 0);
				}
			}
			return;
		}
		if (!JumpAnimationFinished(animation))
			return;

		SetJumpAnimation(player, GetStepAnimation(state + 1).primary, 1.0f);
		++action->mState;
		ResetPlugForStep(player);
		if (action->mTarget != NULL) {
			action->mStepPosition = player->mMoveTranslate;
			action->mStepHeight   = action->mStepTargetY - player->mMoveTranslate.y;
			action->mStepPhase    = 0.0f;
			action->mStepRate     = action->mStepHeight > 6.0f ? 0.8f * (HALF_PI / action->mStepHeight) : 12.0f * DEG2RAD;
			action->mStepForward  = 5.0f;

			// Check the landing point just ahead of Chibi, at the new floor height.
			const XObjFloor& floor = player->mFloors[0];
			const f32 scale        = player->mMoveScale.x;
			const f32 radius       = scale * (floor._14[0] / 100.0f);
			const f32 height       = 0.5f * (scale * (floor._14[1] / 100.0f + floor._04[1] / 100.0f));

			Mtx rotation;
			PSMTXRotRad(rotation, 'y', player->mMoveRotate.y);
			const Vec center = { floor._04[0] / 100.0f, floor._04[1] / 100.0f, floor._04[2] / 100.0f };
			CVec position    = player->mMoveScale * center;
			PSMTXMultVec(rotation, &position, &position);

			const f32 yaw = player->mMoveRotate.y;
			position.x    = 3.0f * (f32)sin(yaw) + (position.x + player->mMoveTranslate.x);
			position.z    = 3.0f * (f32)cos(yaw) + (position.z + player->mMoveTranslate.z);
			position.y    = action->mStepTargetY + 0.5f;

			for (s32 i = 0; i < lbl_8025C400.mObjectCount; ++i) {
				XObj* object    = lbl_8025C400.GetObject(i);
				const u64 flags = object->mStatus.mFlags;
				if (!(flags & 1ULL) || !(flags & 0x10000ULL) || (flags & 0x100000ULL))
					continue;
				const s32 pool = object->GetPool();
				if (pool == 7 || pool == 20 || object->mId == action->mOwner->mId || object->GetKind() >= 10000)
					continue;

				const f32 dx = object->mMoveTranslate.x - position.x;
				const f32 dz = object->mMoveTranslate.z - position.z;
				if (sqrtf(dx * dx + dz * dz) > 100.0f + (radius + object->_6F8))
					continue;

				const CVec from(position);
				const CVec to(position);
				CVec push, contact;
				if ((object->vfFC(&from, &to, radius, height, &push, &contact, NULL, 0) & 3) == 3) {
					action->mStepForward = 0.0f;
					action->mStepHeight *= 0.8f;
					break;
				}
			}

			if (action->mStepPhase < HALF_PI)
				AdvanceStep(action, frames);
		}
		if (action->mTarget == NULL || action->mStepHeight <= 0.0f) {
			StandAfterJump(action);
			action->mTarget = NULL;
		}
		return;
	}

	case XActJump::LOW_STEP_RISE:
	case XActJump::MID_STEP_RISE:
	case XActJump::HIGH_STEP_RISE: {
		const StepAnimation step = GetStepAnimation(action->mState);
		if (!step.IsPlaying(anim))
			SetJumpAnimation(player, step.primary, 1.0f);
		if (action->mStepPhase < HALF_PI) {
			AdvanceStep(action, frames);
		} else if (action->mStepForward == 0.0f) {
			SetJumpAnimation(player, 0x1D, 0.0f);
			action->mState = XActJump::FALL_FROM_STEP;
		} else {
			s32 nextAnim = -1;
			switch (action->mState) {
			case XActJump::LOW_STEP_RISE:
				nextAnim = 0x5C;
				break;
			case XActJump::MID_STEP_RISE:
				nextAnim = 0x62;
				break;
			case XActJump::HIGH_STEP_RISE:
				nextAnim = 0x65;
				break;
			}
			SetJumpAnimation(player, nextAnim, 1.0f);
			++action->mState;
		}
		return;
	}

	case XActJump::LOW_STEP_FINISH:
	case XActJump::MID_STEP_FINISH:
	case XActJump::HIGH_STEP_FINISH: {
		const StepAnimation step = GetStepAnimation(action->mState);
		if (!step.IsPlaying(anim)) {
			SetJumpAnimation(player, step.primary, 1.0f);
		} else if (JumpAnimationFinished(animation)) {
			StandAfterJump(action);
			action->mTarget = NULL;
		} else if (skipLanding) {
			player->SetAnimRate(4.0f, 0x5A0);
		}
		return;
	}

	case XActJump::LIGHT_LANDING:
	case XActJump::SHORT_LANDING:
		if (JumpAnimationFinished(animation) || skipLanding)
			StandAfterJump(action);
		return;
	}
}
