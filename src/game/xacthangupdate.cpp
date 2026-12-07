#include "game/xact.h"
#include "game/cgame.h"
#include "game/csound.h"
#include "game/evt.h"
#include "game/xchr.h"
#include <sysdolphin/aobj.h>
#include <stdlib.h>

extern "C" {
u32 CheckStageFlag(s32 stage, u32 mask);
f32 fn_8008DF34(XObj* object, const Vec* position, s32 floor, BOOL approach, Vec* edge, Vec* normal);
s32 fn_8009DC84(XObjChr* player, s32 group, s32 preferred);
void fn_8009F4F8(CJObj* object, s32 depth, s32* path, f32 x, f32 y, f32 z);
f32 fn_800A2CE4(CJObj* object);
f32 fn_800A2D88(CJObj* object);
f32 fn_800B1EC0(const XObj* object, Vec* point, s32 floor);
HSD_JObj* fn_800B2764(const CJObj* object, s32 depth, s32* path);
void fn_800B2BD0(XObjPlug* plug, BOOL resetJoint);
CVec fn_800BAD80(CJObj* object, s32 depth, s32* path);
void fn_800BB3D0(CXObj* object, s32 depth, s32* path, f32 angle);
void fn_800C7810(CJObj* object, s32 depth, s32* path, const Vec& position);
void fn_800C9B74(HSD_JObj* joint, f32 angle);
void fn_800C9C34(XObj* object);
void fn_800C9D54(XActJump* action, f32 strength);
CVec fn_800CDAB4(const XActHang* action);
void PSMTXRotRad(Mtx matrix, char axis, f32 angle);
}

static inline void SetHangAnimation(XObjChr* player, s32 id, f32 blend, BOOL force = FALSE, f32 frame = 0.0f)
{
	player->SetAnim(id, force, NULL, NULL, NULL, frame, 1.0f, blend, 10.0f);
}

static inline bool HangAnimationFinished(const HSD_AObj* animation)
{
	return (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) != 0;
}

static inline void ClearHang(XActHang* action)
{
	action->mState  = XActHang::IDLE;
	action->mTarget = NULL;
}

static inline void ResetPlugForHang(XObjChr* player)
{
	if (CheckStageFlag(lbl_8025C400.mStage, 1) && player->mPlug._D3C != 0) {
		fn_800B2BD0(&player->mPlug, TRUE);
		fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), 0x37, 255);
	}
}

static inline void RefreshHangFloor(XActHang* action)
{
	const s32 floor = fn_8009DC84(action->mOwner, 1, action->mTargetFloor);
	if (floor >= 0)
		action->mTargetFloor = floor;
}

static inline bool IsRoundHangFloor(const XActHang* action)
{
	return action->mTarget->mFloors[action->mTargetFloor].mId == 0;
}

static inline CVec PlanarPosition(const Vec& position)
{
	return CVec(position.x, 0.0f, position.z);
}

static inline f32 HangFloorHeading(const Vec& position, const Vec& anchor)
{
	return (f32)atan2(anchor.x - position.x, anchor.z - position.z);
}

static inline void RememberHangFloor(XActHang* action)
{
	CVec position          = PlanarPosition(action->mOwner->mMoveTranslate);
	CVec anchor            = PlanarPosition(GetTargetFloorPosition(action));
	action->mFloorAnchor   = anchor;
	action->mFloorDistance = PSVECDistance(&position, &anchor);
}

static inline void MoveToHangJoint(XObjChr* player)
{
	s32 root = 0;
	player->SetPos(fn_8007E7C8(player, 1, &root), 0);
	fn_800C9C34(player);
	fn_8009F4F8(player, 1, &root, 0.0f, 0.0f, 0.0f);
}

/**
 * @note Address: 0x800CBDCC
 * @note Size: 0x1CE8
 */
extern "C" void fn_800CBDCC(XActHang* action, s32 anim, HSD_AObj* animation, u32, f32 frame, f32 endFrame)
{
	XObjChr* const& player = action->mOwner;
	switch (action->mState) {
	case XActHang::APPROACH_LEDGE: {
		static CVec edge;
		static CVec normal;
		static CVec start;

		if (anim != 0x13) {
			if (action->mTarget != NULL) {
				const f32 yaw = fn_8008DF34(action->mTarget, &player->mMoveTranslate, action->mTargetFloor, TRUE, &edge, &normal);
				if (__fpclassifyf(yaw) == FP_NAN) {
					ClearHang(action);
					return;
				}
				fn_800BADAC(player);
				SetHangAnimation(player, 0x13, 0.0f);
				player->SetRotationY(yaw, 0);
				start.Set(player->mMoveTranslate);
				edge.y = start.y;
			}
			ResetPlugForHang(player);
			return;
		}

		if (HangAnimationFinished(animation)) {
			SetHangAnimation(player, 0x14, 1.0f);
			action->mState         = XActHang::HANGING;
			action->mMoveDirection = 0;
			if (action->mTarget != NULL) {
				if (IsRoundHangFloor(action)) {
					RememberHangFloor(action);
				} else {
					player->SetPos(edge - normal * 4.0f, 0);
				}
			}
		} else if (action->mTarget != NULL) {
			if (IsRoundHangFloor(action)) {
				const f32 radius = player->mMoveScale.x * fn_800CDAB4(action).x;
				CVec position    = PlanarPosition(player->mMoveTranslate);
				CVec anchor      = PlanarPosition(GetTargetFloorPosition(action));
				if (PSVECDistance(&position, &anchor) < radius + 4.0f) {
					const f32 yaw = player->mMoveRotate.y;
					const f32 x   = (f32)sin(yaw);
					player->SetTranslateX(player->mMoveTranslate.x - 0.2f * x, 0);
					const f32 z = (f32)cos(yaw);
					player->SetTranslateZ(player->mMoveTranslate.z - 0.2f * z, 0);
				}
			} else {
				const CVec destination  = edge - normal * 4.0f;
				const CVec displacement = destination - start;
				player->SetPos(destination - displacement * (1.0f - frame / endFrame), 0);
			}
		}
		return;
	}

	case XActHang::TURN_TO_HANG:
		if (anim != 0x18) {
			SetHangAnimation(player, 0x18, 1.0f);
			if (action->mTarget != NULL) {
				const f32 yaw = fn_800B1EC0(action->mTarget, &player->mMoveTranslate, action->mTargetFloor);
				player->SetRotationY(yaw, 0);
			}
		} else if (HangAnimationFinished(animation)) {
			s32 root = 0;
			MoveToHangJoint(player);
			player->SetRotationY(PI + player->mMoveRotate.y, 0);
			fn_800BB3D0(player, 1, &root, 0.0f);
			SetHangAnimation(player, 0x14, 1.0f);
			player->UpdateAnim(0);

			const CVec joint      = fn_8007E7C8(player, 1, &root);
			const CVec correction = player->mMoveTranslate - joint;
			player->SetPos(player->mMoveTranslate + correction, 1);
			fn_800C9C34(player);
			action->mState         = XActHang::HANGING;
			action->mMoveDirection = 0;
		}
		return;

	case XActHang::GRAB_TRANSITION:
		if (anim != 0x7A && anim != 0xCA) {
			if (action->mTarget != NULL) {
				RefreshHangFloor(action);
				const f32 heading     = IsRoundHangFloor(action) ? HangFloorHeading(player->mMoveTranslate, GetTargetFloorPosition(action))
				                                                 : fn_800B1EC0(action->mTarget, &player->mMoveTranslate, action->mTargetFloor);
				const f32 back        = PI + WrapAngle(PI + heading);
				action->mTargetOffset = player->mMoveTranslate - action->mTarget->mMoveTranslate;

				CVec position(player->mMoveTranslate);
				position.x += 1.5f * (f32)sin(back);
				position.z += 1.5f * (f32)cos(back);
				player->SetPos(position, 0);
				fn_800C9C34(player);
			}
			SetHangAnimation(player, 0x7A, 0.0f);
			return;
		}

		if (HangAnimationFinished(animation)) {
			player->SetPos(action->mTarget->mMoveTranslate + action->mTargetOffset, 0);
			fn_800C9C34(player);
			ClearHang(action);
			player->mJump.mState = XActJump::FALL_FROM_LEDGE;
			ResetPlugForHang(player);
			return;
		}
		if (!action->mStickPointsAway)
			return;

		{
			const f32 duration = fn_800A2CE4(player);
			if (fn_800A2D88(player) / duration <= 0.6f) {
				SetHangAnimation(player, 0x11, 0.0f);
				player->_A2C = 3;
				ClearHang(action);
				return;
			}
		}

		player->SetPos(action->mTarget->mMoveTranslate + action->mTargetOffset, 0);
		fn_800C9C34(player);
		if (player->GetAttachment() == 2 || player->mLift.mState != 0) {
			player->mJump.mState = XActJump::FALLING;
			ClearHang(action);
			ResetPlugForHang(player);
		} else if (action->mTarget != NULL && (action->mTarget->mStatus.mFlags & 0x800000000ULL)) {
			player->mLadder.SetState(XActLadder::MOUNT_FROM_LEDGE, action->mTarget);
			ClearHang(action);
		} else {
			if (action->mTarget != NULL && (action->mTarget->mStatus.mFlags & 0x1000000000ULL)) {
				player->mRope.SetState(XActRope::MOUNT_FROM_LEDGE, action->mTarget);
				ClearHang(action);
			} else {
				action->mState = XActHang::GRAB_FROM_JUMP;
			}
			return;
		}
		// The aborted grab and ladder handoff still update the plug below.
		// Fall through.

	case XActHang::GRAB_FROM_JUMP: {
		s32 root = 0;
		if (anim == 0x76) {
			if (HangAnimationFinished(animation)) {
				HSD_JObj* joint    = fn_800B2764(player, 1, &root);
				const f32 childYaw = HSD_JObjGetRotationY(joint);
				player->SetRotationY(HSD_JObjGetRotationY(player->mJObj) + childYaw, 0);
				fn_800C9B74(joint, 0.0f);

				SetHangAnimation(player, 0x13, 1.0f);
				const f32 end = fn_800A2CE4(player);
				SetHangAnimation(player, 0x13, 1.0f, TRUE, end);
				player->UpdateAnim(0);

				const CVec jointPosition = fn_800BAD80(player, 1, &root);
				// Reading the world position updates the joint matrix before the pose changes.
				fn_8007E7C8(player, 1, &root);
				fn_800C7810(player, 1, &root, jointPosition);
				SetHangAnimation(player, 0x14, 1.0f);
				action->mState         = XActHang::HANGING;
				action->mMoveDirection = 0;
				if (action->mTarget != NULL && IsRoundHangFloor(action))
					RememberHangFloor(action);
			}
			return;
		}

		if (action->mTarget != NULL) {
			RefreshHangFloor(action);
			CVec edge(0.0f, 0.0f, 0.0f);
			f32 yaw;
			if (IsRoundHangFloor(action)) {
				yaw = PI + HangFloorHeading(player->mMoveTranslate, GetTargetFloorPosition(action));
			} else {
				yaw = PI + fn_8008DF34(action->mTarget, &player->mMoveTranslate, action->mTargetFloor, FALSE, &edge, NULL);
				if (__fpclassifyf(yaw) == FP_NAN) {
					player->mJump.mState = XActJump::FALLING;
					ClearHang(action);
					return;
				}
			}
			yaw = WrapAngle(yaw);
			player->SetRotationY(yaw, 0);

			// Use the reach animation's last pose to anchor the grab.
			SetHangAnimation(player, 0x13, 1.0f, TRUE);
			const f32 end = fn_800A2CE4(player);
			SetHangAnimation(player, 0x13, 1.0f, TRUE, end);
			player->UpdateAnim(0);

			CVec jointPosition    = fn_800BAD80(player, 1, &root);
			const CVec worldJoint = fn_8007E7C8(player, 1, &root);
			CVec offset           = worldJoint - player->mMoveTranslate;
			offset.y              = -offset.y;
			player->SetPos(player->mMoveTranslate + offset, 0);
			fn_800C9C34(player);

			SetHangAnimation(player, 0x76, 1.0f);
			jointPosition.x = -jointPosition.x;
			jointPosition.z = -jointPosition.z;
			fn_800C7810(player, 1, &root, jointPosition);

			CVec position(player->mMoveTranslate);
			f32 clearance = 1.0f;
			if (IsRoundHangFloor(action)) {
				CVec from            = PlanarPosition(player->mMoveTranslate);
				CVec anchor          = PlanarPosition(GetTargetFloorPosition(action));
				yaw                  = PI + HangFloorHeading(from, anchor);
				const f32 distance   = PSVECDistance(&from, &anchor);
				const f32 floorScale = fn_800CDAB4(action).x;
				clearance += distance - player->mMoveScale.x * floorScale;
			} else {
				position.x = edge.x;
				position.z = edge.z;
			}

			yaw            = WrapAngle(yaw);
			const f32 away = PI + yaw;
			position.x += clearance * (f32)sin(away);
			position.z += clearance * (f32)cos(away);
			Mtx rotation;
			Vec anchorOffset = action->_10;
			PSMTXRotRad(rotation, 'y', yaw);
			PSMTXMultVec(rotation, &anchorOffset, &anchorOffset);
			position.x += anchorOffset.x;
			position.z += anchorOffset.z;
			player->SetPos(position, 0);
			fn_800C9C34(player);
		}
		ResetPlugForHang(player);
		return;
	}

	case XActHang::HANGING: {
		const s32 hangAnim = action->mMoveDirection == -1 ? 0x16 : action->mMoveDirection == 1 ? 0x15 : 0x14;
		if (anim != hangAnim)
			SetHangAnimation(player, hangAnim, 1.0f);
		return;
	}

	case XActHang::CLIMB:
	case XActHang::CLIMB_ALT: {
		const s32 climbAnim = action->mState == XActHang::CLIMB_ALT ? 0x7D : 0x17;
		if (anim != climbAnim) {
			SetHangAnimation(player, climbAnim, 1.0f);
		} else if (HangAnimationFinished(animation)) {
			MoveToHangJoint(player);
			SetHangAnimation(player, 0x11, 0.0f);
			player->_A2C = 3;
			ClearHang(action);
		}
		return;
	}

	case XActHang::FORCE_DROP:
		SetHangAnimation(player, 0x19, 1.0f, TRUE, 15.0f);
		action->mState = XActHang::DROP;
		// Fall through.

	case XActHang::DROP:
		if (anim != 0x19) {
			SetHangAnimation(player, 0x19, 1.0f);
			return;
		}
		if (!HangAnimationFinished(animation))
			return;
		SetHangAnimation(player, 0x1A, 1.0f);
		action->mState  = XActHang::FALLING;
		action->mTarget = NULL;
		// Fall through.

	case XActHang::FALLING: {
		const f32 clearance = player->_146D8 ? player->mMoveTranslate.y - player->_790 : 0.0f;
		if (clearance <= 0.0f) {
			if (player->mFallDistance > 30.0f) {
				action->mState = XActHang::IDLE;
				SetHangAnimation(player, 0x8E, 1.0f);
				player->mJump.mState = XActJump::HARD_LANDING;
				fn_800C9D54(&player->mJump, player->mFallDistance);
				player->vf12C(1, 255, 0, 0, 0.0f);
				player->vf12C(1, 0, 0, 0, 0.3f);
				fn_80023EE0(reinterpret_cast<CScrnColor*>(lbl_8025C400.mHitFlashColor), 255, 0, 0, 0, 100, 100, 200, 0, 0.3f);
			} else {
				SetHangAnimation(player, 0x1B, 1.0f);
				action->mState = XActHang::LANDING;
			}
		} else if (player->GetAttachment() == 1) {
			action->mState         = XActHang::IDLE;
			player->mCopter.mState = XActCopter::DESCEND_ANIM_1A;
		}
		return;
	}

	case XActHang::LANDING:
		if (HangAnimationFinished(animation)) {
			SetHangAnimation(player, 0x11, 1.0f);
			player->_A2C   = 3;
			action->mState = XActHang::IDLE;
		}
		return;
	}
}

/**
 * @note Address: 0x800CDAB4
 * @note Size: 0xF4
 */
extern "C" CVec fn_800CDAB4(const XActHang* action)
{
	const XObj* target     = action->mTarget;
	const XObjFloor& floor = target->mFloors[action->mTargetFloor];
	const Vec dimensions   = { floor._14[0] / 100.0f, floor._14[1] / 100.0f, floor._14[2] / 100.0f };
	return target->mMoveScale * dimensions;
}

/**
 * @note Address: 0x800CDBA8
 * @note Size: 0x578
 */
extern "C" void fn_800CDBA8(XActHang* action)
{
	XObjChr* player        = action->mOwner;
	const XObjFloor& floor = player->mFloors[0];
	const f32 scale        = player->mMoveScale.x;
	const f32 radius       = scale * (floor._14[0] / 100.0f);
	const f32 height       = 0.5f * (scale * (floor._14[1] / 100.0f + floor._04[1] / 100.0f));

	s32 jointIndex = 0;
	CVec position  = fn_8007E7C8(player, 1, &jointIndex);
	position.y += 0.5f;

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
		if ((object->vfFC(&from, &to, radius, height, &push, &contact, NULL, 0) & 3) == 3)
			return;
	}

	// Pick a climb animation only after the pose clears all candidate objects.
	action->mState = (rand() & 7) == 0 ? XActHang::CLIMB_ALT : XActHang::CLIMB;
}
