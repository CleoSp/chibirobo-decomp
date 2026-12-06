#include "game/xact.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/csound.h"
#include "game/evt.h"
#include "game/gmath.h"
#include "game/xchr.h"
#include <sysdolphin/aobj.h>

extern "C" {
u32 CheckStageFlag(s32 stage, u32 mask);
void fn_8009F4F8(CJObj* object, s32 depth, s32* path, f32 x, f32 y, f32 z);
void fn_800B2BD0(XObjPlug* plug, BOOL resetJoint);
CVec fn_800BAD80(CJObj* object, s32 depth, s32* path);
void fn_800BB3D0(CXObj* object, s32 depth, s32* path, f32 angle);
void fn_800C7810(CJObj* object, s32 depth, s32* path, const Vec& position);
void fn_800C9C34(XObj* object);
void fn_800C9D54(XActJump* action, f32 strength);
void PSMTXRotRad(Mtx matrix, char axis, f32 angle);

// Joint-path entries for the rope animations.
extern s32 lbl_806601E8, lbl_806601EC, lbl_806601F0, lbl_806601F4, lbl_806601F8;
extern s32 lbl_806601FC, lbl_80660200, lbl_80660204, lbl_80660208, lbl_8066020C;
extern s32 lbl_80660210, lbl_80660214, lbl_80660218;
}

static inline void SetRopeAnimation(XObjChr* player, s32 id, f32 blend, BOOL force = FALSE, f32 startFrame = 0.0f)
{
	player->SetAnim(id, force, NULL, NULL, NULL, startFrame, 1.0f, blend, 10.0f);
}

static inline bool RopeAnimationFinished(const HSD_AObj* animation)
{
	return (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) != 0;
}

static inline void PlayRopeSound(s32 id)
{
	fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), id, 255);
}

static inline void ResetPlugForRope(XObjChr* const& player, bool ready)
{
	if (CheckStageFlag(lbl_8025C400.mStage, 1) && player->mPlug._D3C != 0 && ready) {
		fn_800B2BD0(&player->mPlug, TRUE);
		PlayRopeSound(0x37);
	}
}

static inline void RotateRopeOffset(Vec& offset, f32 yaw)
{
	Mtx rotation;
	PSMTXRotRad(rotation, 'y', yaw);
	PSMTXMultVec(rotation, &offset, &offset);
}

static inline void RememberRopeApproach(XActRope* action, bool fromBelow)
{
	const XObjChr* player = action->mOwner;
	const XObj* target    = action->mTarget;
	CVec position         = player->mMoveTranslate;
	CVec anchor           = target->mMoveTranslate;
	position.y            = 0.0f;
	anchor.y              = 0.0f;

	if (fromBelow) {
		CVec grip = action->_10;
		grip.y    = 0.0f;
		RotateRopeOffset(grip, player->mMoveRotate.y);
		PSVECSubtract(&anchor, &grip, &anchor);
	} else {
		CVec ledgeOffset(0.0f, 0.0f, -0.5f);
		RotateRopeOffset(ledgeOffset, target->mMoveRotate.y);
		PSVECAdd(&anchor, &ledgeOffset, &anchor);
	}

	action->mApproachAnchor   = anchor;
	action->mApproachDistance = PSVECDistance(&anchor, &position);
	action->mApproachYaw      = (f32)atan2(position.x - anchor.x, position.z - anchor.z);
}

static inline void TrackRopeAnchor(XActRope* action)
{
	const XObj* target  = action->mTarget;
	const CVec movement = target->mMoveTranslate - target->_264;
	action->mApproachAnchor.x += movement.x;
	action->mApproachAnchor.z += movement.z;
}

static inline void AdvanceRopeApproach(XActRope* action, u32 frames, f32 speed)
{
	XObjChr* const& player = action->mOwner;
	action->mApproachDistance -= speed * frames;
	if (action->mApproachDistance < 0.0f)
		action->mApproachDistance = 0.0f;
	player->SetTranslateX(action->mApproachAnchor.x + action->mApproachDistance * (f32)sin(action->mApproachYaw), 0);
	player->SetTranslateZ(action->mApproachAnchor.z + action->mApproachDistance * (f32)cos(action->mApproachYaw), 0);
}

static inline void SnapToRopeAnchor(XActRope* action)
{
	action->mOwner->SetTranslateX(action->mApproachAnchor.x, 0);
	action->mOwner->SetTranslateZ(action->mApproachAnchor.z, 0);
}

static inline f32 RopeFloorClearance(const XObjChr* player)
{
	return player->_146D8 ? player->mMoveTranslate.y - player->_790 : 0.0f;
}

static inline void StandAfterRope(XActRope* action)
{
	XObjChr* player = action->mOwner;
	SetRopeAnimation(player, 0x11, 0.0f);
	player->_A2C   = 3;
	action->mState = XActRope::IDLE;
}

/**
 * @note Address: 0x800C5B98
 * @note Size: 0x1C78
 */
extern "C" void fn_800C5B98(XActRope* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32)
{
	XObjChr* const& player = action->mOwner;

	switch (action->mState) {
	case XActRope::MOUNT_FROM_BOTTOM:
		if (anim != 0x21) {
			SetRopeAnimation(player, 0x21, 0.0f);
			if (action->mTarget != NULL) {
				const f32 dx = action->mTarget->mMoveTranslate.x - player->mMoveTranslate.x;
				const f32 dz = action->mTarget->mMoveTranslate.z - player->mMoveTranslate.z;
				player->SetRotationY(WrapAngle((f32)atan2(dx, dz)), 0);
				RememberRopeApproach(action, true);
			}
		} else if (RopeAnimationFinished(animation)) {
			SetRopeAnimation(player, 0x8C, 0.0f);
			action->mState = XActRope::CLIMBING;
		} else {
			if (action->mTarget != NULL) {
				TrackRopeAnchor(action);
				if (action->mApproachDistance > 0.0f && frame > 20.0f)
					AdvanceRopeApproach(action, frames, 0.2f);
				else
					SnapToRopeAnchor(action);
			}
			ResetPlugForRope(player, frame >= 28.0f);
		}
		break;

	case XActRope::MOUNT_FROM_TOP:
		if (anim != 0x98) {
			SetRopeAnimation(player, 0x98, 0.0f);
			if (action->mTarget != NULL) {
				player->SetRotationY(WrapAngle(action->mTarget->mMoveRotate.y), 0);
				RememberRopeApproach(action, false);
			}
		} else if (RopeAnimationFinished(animation)) {
			s32 gripPath    = lbl_806601E8;
			const CVec grip = fn_8007E7C8(player, 1, &gripPath);
			CVec offset     = action->_10;
			RotateRopeOffset(offset, action->mTarget->mMoveRotate.y);
			player->SetPos(grip.x + offset.x, grip.y - offset.y, grip.z + offset.z, 0);
			fn_800C9C34(player);

			player->SetRotationY(PI + player->mMoveRotate.y, 0);
			s32 rotationPath = lbl_806601EC;
			fn_800BB3D0(player, 1, &rotationPath, 0.0f);
			s32 positionPath = lbl_806601F0;
			fn_800C7810(player, 1, &positionPath, action->_10);
			SetRopeAnimation(player, 0x8C, 0.0f);
			action->mState = XActRope::CLIMBING;
		} else {
			if (action->mTarget != NULL) {
				TrackRopeAnchor(action);
				if (action->mApproachDistance > 0.0f && frame > 80.0f)
					AdvanceRopeApproach(action, frames, 0.2f);
			}
			ResetPlugForRope(player, frame >= 80.0f);
		}
		break;

	case XActRope::MOUNT_FROM_LEDGE:
		if (anim != 0x85) {
			if (action->mTarget != NULL) {
				player->SetRotationY(action->mTarget->mMoveRotate.y, 0);
				SetRopeAnimation(player, 0x8A, 1.0f, TRUE);
				player->UpdateAnim(0);

				// Keep the joint lookup and its missing-joint assertion.
				s32 posePath = lbl_806601F4;
				fn_800BAD80(player, 1, &posePath);
				s32 gripPath      = lbl_806601F8;
				const CVec grip   = fn_8007E7C8(player, 1, &gripPath);
				const CVec offset = grip - player->mMoveTranslate;
				player->SetTranslateY(-offset.y + player->mMoveTranslate.y, 0);

				SetRopeAnimation(player, 0x85, 1.0f);
				RememberRopeApproach(action, false);
			}
			ResetPlugForRope(player, true);
		} else if (RopeAnimationFinished(animation)) {
			s32 turnPath       = lbl_806601FC;
			HSD_JObj* joint    = GetJointByPath(player->mJObj, &turnPath, 1);
			const f32 jointYaw = HSD_JObjGetRotationY(joint);
			player->SetRotationY(HSD_JObjGetRotationY(player->mJObj) + jointYaw, 0);
			HSD_JObjSetRotationY(joint, 0.0f);

			s32 gripPath    = lbl_80660200;
			CVec gripOffset = fn_8007E7C8(player, 1, &gripPath) - player->mMoveTranslate;
			gripOffset.y    = 0.0f;
			CVec ropeOffset = action->_10;
			RotateRopeOffset(ropeOffset, HSD_JObjGetRotationY(player->mJObj));
			ropeOffset.y = 0.0f;
			player->SetPos(player->mMoveTranslate - (gripOffset + ropeOffset), 0);
			fn_800C9C34(player);

			s32 positionPath = lbl_80660204;
			fn_800C7810(player, 1, &positionPath, action->_10);
			SetRopeAnimation(player, 0x8C, 0.0f);
			action->mState = XActRope::CLIMBING;
		} else if (action->mTarget != NULL) {
			TrackRopeAnchor(action);
			if (action->mApproachDistance > 0.0f)
				AdvanceRopeApproach(action, frames, 0.4f);
			else
				SnapToRopeAnchor(action);
		}
		break;

	case XActRope::ENTER_CLIMB:
		SetRopeAnimation(player, 0x8C, 1.0f);
		action->mState = XActRope::CLIMBING;
		break;

	case XActRope::CLIMBING:
		if (anim == 0x8B) {
			if (RopeAnimationFinished(animation))
				SetRopeAnimation(player, action->mMoveDirection == XActRope::CLIMB_UP ? 0x8D : 0x8C, 1.0f);
		} else if (anim == 0x8D) {
			if (RopeAnimationFinished(animation))
				SetRopeAnimation(player, action->mMoveDirection == XActRope::CLIMB_UP ? 0x8B : 0x8A, 1.0f);
		} else if (action->mMoveDirection == XActRope::CLIMB_UP || action->mMoveDirection == XActRope::FINISH_CLIMB_STEP) {
			if (anim == 0x8A)
				SetRopeAnimation(player, 0x8B, 1.0f);
			else if (anim == 0x8C)
				SetRopeAnimation(player, 0x8D, 1.0f);
#if defined(VERSION_PAL)
			else if (anim == 0x23)
				SetRopeAnimation(player, 0x8C, 0.0f);
#endif
		} else if (action->mMoveDirection == XActRope::SLIDE_DOWN) {
			if (RopeFloorClearance(player) > 0.0f) {
				if (anim != 0x23)
					SetRopeAnimation(player, 0x23, 0.0f);
			} else {
				action->mState = XActRope::LET_GO;
				SetRopeAnimation(player, 0x25, 0.0f);
			}
		} else if (anim == 0x23) {
			SetRopeAnimation(player, 0x8C, 0.0f);
		}

		if (action->mMoveDirection == XActRope::CLIMB_UP || action->mMoveDirection == XActRope::FINISH_CLIMB_STEP) {
			if (action->mTarget != NULL) {
				s32 handPath[2] = { lbl_80660208, lbl_8066020C };
				const CVec hand = fn_8007E7C8(player, 2, handPath);
				const f32 top   = action->mTarget->_6FC[0];
				if (hand.y >= top) {
					player->SetTranslateY(top - action->_10.y, 0);
					SetRopeAnimation(player, 0x24, 0.0f);
					action->mState = XActRope::LEAVE_AT_TOP;
					break;
				}
			}
			PlayRopeSound(0x11);
		} else if (action->mMoveDirection == XActRope::SLIDE_DOWN) {
			PlayRopeSound(0x15);
		}

		if (action->mTarget != NULL) {
			const f32 desired = WrapAngle(PI + action->mTarget->mMoveRotate.y);
			const f32 current = player->mMoveRotate.y;
			f32 yaw;
			if (WrapAngle(desired - current) >= PI) {
				yaw = current - (2.0f * DEG2RAD) * frames;
				if (WrapAngle(desired - yaw) < PI)
					yaw = desired;
			} else {
				yaw = current + (2.0f * DEG2RAD) * frames;
				if (WrapAngle(desired - yaw) > PI)
					yaw = desired;
			}

			if (anim == 0x34 || anim == 0x8B || anim == 0x8D || anim == 0x23)
				player->SetRotationY(yaw, 0);
			fn_800C5A7C(action, yaw);
		}
		break;

	case XActRope::LEAVE_AT_TOP:
		if (anim != 0x24) {
			SetRopeAnimation(player, 0x24, 0.0f);
		} else if (RopeAnimationFinished(animation)) {
			s32 stepPath = lbl_80660210;
			player->SetPos(fn_8007E7C8(player, 1, &stepPath), 0);
			fn_800C9C34(player);
			s32 resetPath = lbl_80660214;
			fn_8009F4F8(player, 1, &resetPath, 0.0f, 0.0f, 0.0f);
			StandAfterRope(action);
			action->mTarget = NULL;
		}
		break;

	case XActRope::FORCED_DROP:
		SetRopeAnimation(player, 0x25, 1.0f, TRUE, 20.0f);
		action->mState = XActRope::LET_GO;
		// Fall through using the animation sample from the start of the update.
	case XActRope::LET_GO:
		if (anim != 0x25) {
			SetRopeAnimation(player, 0x25, 0.0f);
		} else if (RopeAnimationFinished(animation)) {
			if (player->GetAttachment() == ATTACHMENT_COPTER) {
				action->mState         = XActRope::IDLE;
				player->mCopter.mState = XActCopter::DESCEND_ANIM_38;
			} else {
				SetRopeAnimation(player, 0x38, 0.0f);
				action->mState = XActRope::FALLING;
			}
			action->mTarget = NULL;
		}
		break;

	case XActRope::FALLING:
		if (RopeFloorClearance(player) <= 0.0f) {
			if (player->mFallDistance > 30.0f) {
				SetRopeAnimation(player, 0x91, 1.0f);
				action->mState = XActRope::HARD_LANDING;
				fn_800C9D54(&player->mJump, player->mFallDistance);
				player->vf12C(1, 255, 0, 0, 0.0f);
				player->vf12C(1, 0, 0, 0, 0.3f);
				fn_80023EE0(reinterpret_cast<CScrnColor*>(lbl_8025C400.mHitFlashColor), 255, 0, 0, 0, 100, 100, 200, 0, 0.3f);
			} else {
				SetRopeAnimation(player, 0x59, 1.0f);
				action->mState = XActRope::LANDING;
			}
		}
		break;

	case XActRope::LANDING:
		if (RopeAnimationFinished(animation))
			StandAfterRope(action);
		break;

	case XActRope::HARD_LANDING:
		if (RopeAnimationFinished(animation)) {
			action->mState = XActRope::IDLE;
			SetRopeAnimation(player, 0x8F, 1.0f);
			player->mJump.mState = XActJump::STUNNED;
			reinterpret_cast<CParticle*>(lbl_8025C400.mParticle)->Create(0x10015, 0, player->mJObj, TRUE);
			PlayRopeSound(0x1A);
			PlayRopeSound(0x36);
		}
		break;
	}

	if (action->mState == XActRope::CLIMBING) {
		s32 gripPath   = lbl_80660218;
		HSD_JObj* grip = GetJointByPath(player->mJObj, &gripPath, 1);
		if (grip != NULL)
			player->Push(grip, 2, action->_10.y);
	}
}
