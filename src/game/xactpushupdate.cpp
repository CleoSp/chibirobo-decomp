#include "game/xact.h"
#include "game/gmath.h"
#include "game/xchr.h"
#include "game/xobjchr.h"
#include <sysdolphin/aobj.h>

extern "C" {
f32 fn_8008A944(XObj* object, f32 radius, f32 height);
BOOL fn_8008ADA0(XObj* object, const Vec* direction, u8 axes, f32 x, f32 z);
f32 fn_8008DF34(XObj* object, const Vec* position, s32 floor, BOOL approach, Vec* edge, Vec* normal);
void PSMTXRotRad(Mtx matrix, char axis, f32 angle);
}

static const u64 TIP_WHEN_UNSUPPORTED = 0x0000004000000000ULL;
static const u64 TIPPING              = 0x1000000000000000ULL;
static const f32 PUSH_EDGE_TOLERANCE  = 0.1f * DEG2RAD;

enum PushSide {
	PUSH_SIDE_OTHER,
	PUSH_SIDE_POSITIVE_X,
	PUSH_SIDE_NEGATIVE_X,
	PUSH_SIDE_POSITIVE_Z,
	PUSH_SIDE_NEGATIVE_Z,
};

static inline bool NearEdgeAngle(f32 angle, f32 cardinal)
{
	return angle > cardinal - PUSH_EDGE_TOLERANCE && angle < cardinal + PUSH_EDGE_TOLERANCE;
}

static inline PushSide GetPushSide(f32 angle)
{
	if (NearEdgeAngle(angle, HALF_PI))
		return PUSH_SIDE_POSITIVE_X;
	if (NearEdgeAngle(angle, 3.0f * HALF_PI))
		return PUSH_SIDE_NEGATIVE_X;
	if (NearEdgeAngle(angle, 0.0f))
		return PUSH_SIDE_POSITIVE_Z;
	if (NearEdgeAngle(angle, PI))
		return PUSH_SIDE_NEGATIVE_Z;
	return PUSH_SIDE_OTHER;
}

static inline void PlayPushAnimation(XObjChr* player, s32 id, f32 blend)
{
	player->SetAnim(id, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, blend, 10.0f);
}

static inline void StandAfterPush(XActPush* action, f32 blend)
{
	XObjChr* player = action->mOwner;
	PlayPushAnimation(player, 0x11, blend);
	player->_A2C   = 3;
	action->mState = XActPush::IDLE;
}

static inline void TipPushedObject(XObj* target, PushSide side)
{
	target->mStatus.mFlags |= TIPPING;
	const XObjFloor& floor = *target->mFloors;
	const Vec extent       = { floor._14[0] / 100.0f, floor._14[1] / 100.0f, floor._14[2] / 100.0f };
	Vec rotation           = target->mMoveRotate;
	Vec speed              = target->mMoveRotate.mSpeed;
	const f32 width        = 2.0f / sqrtf(3.0f);

	// Retail defines horizontal offsets only for its four edge angles.
	// The comparison build retains the object's offsets outside those ranges.
	f32 offsetX = target->_794.x;
	f32 offsetZ = target->_794.z;
	switch (side) {
	case PUSH_SIDE_POSITIVE_X:
		rotation.z -= HALF_PI;
		speed.z = 0.1f;
		offsetX = (extent.x * width) * 0.5f;
		offsetZ = 0.0f;
		break;
	case PUSH_SIDE_NEGATIVE_X:
		rotation.z += HALF_PI;
		speed.z = 0.1f;
		offsetX = -(extent.x * width) * 0.5f;
		offsetZ = 0.0f;
		break;
	case PUSH_SIDE_POSITIVE_Z:
		rotation.x += HALF_PI;
		speed.x = 0.1f;
		offsetX = 0.0f;
		offsetZ = (extent.z * width) * 0.5f;
		break;
	case PUSH_SIDE_NEGATIVE_Z:
		rotation.x -= HALF_PI;
		speed.x = 0.1f;
		offsetX = 0.0f;
		offsetZ = -(extent.z * width) * 0.5f;
		break;
	case PUSH_SIDE_OTHER:
		break;
	}

	target->mMoveRotate.mTarget.Set(rotation);
	target->mMoveRotate.mSpeed.Set(speed);
	target->_794.Set(offsetX, -(extent.y * width) * 0.5f, offsetZ);
}

/**
 * @note Address: 0x800C494C
 * @note Size: 0x924
 */
extern "C" void fn_800C494C(XActPush* action, u32)
{
	if (action->_24 == XActPush::STOP_TRACKING)
		return;
	XObj* target = action->mTarget;
	if (target == NULL || !(target->mStatus.mFlags & 1ULL))
		return;

	if (action->_24 == XActPush::CAPTURE_GRIP) {
		target->mStatus.mFlags |= XActPush::TARGET_HELD;
		const CVec hand = GetPlayerCarryJointWorldPosition(action->mOwner);
		action->_10     = target->mMoveTranslate - hand;
	} else if (action->_24 == XActPush::FOLLOW_GRIP) {
		const CVec hand      = GetPlayerCarryJointWorldPosition(action->mOwner);
		XObj* edgeObject     = action->mTarget;
		const XObjEdge& edge = edgeObject->mEdges[edgeObject->_784];
		CObjVec& position    = action->mOwner->mMoveTranslate;
		Vec from             = { edgeObject->mMoveTranslate.x + edge.mFrom.x, position.y, edgeObject->mMoveTranslate.z + edge.mFrom.z };
		Vec to               = { edgeObject->mMoveTranslate.x + edge.mTo.x, position.y, edgeObject->mMoveTranslate.z + edge.mTo.z };
		CVec normal;
		fn_8018E824(&position, &from, &to, &normal);
		const f32 yaw      = WrapAngle((f32)atan2(normal.x, normal.z));
		const f32 localYaw = WrapAngle(yaw - edgeObject->mMoveRotate.y);

		Mtx rotation;
		PSMTXRotRad(rotation, 'y', localYaw);
		CVec direction(0.0f, 0.0f, action->mMoveDirection);
		PSMTXMultVec(rotation, &direction, &direction);
		const bool alongX      = NearEdgeAngle(localYaw, HALF_PI) || NearEdgeAngle(localYaw, 3.0f * HALF_PI);
		action->mTargetClamped = fn_8008ADA0(target, &direction, alongX ? 1 : 2, hand.x + action->_10.x, hand.z + action->_10.z);

		CVec movement = target->mMoveTranslate - target->_264;
		target->vf130(&movement);

		if (target->mStatus.mFlags & TIP_WHEN_UNSUPPORTED) {
			const f32 ground = fn_8008A944(target, 0.1f, 0.1f);
			if (ground < target->mMoveTranslate.y - 5.0f) {
				target->mStatus.mFlags &= ~XActPush::TARGET_HELD;
				fn_800C5A00(action);
				StandAfterPush(action, 0.0f);
				TipPushedObject(target, GetPushSide(localYaw));
			}
		}
	}
}

/**
 * @note Address: 0x800C5270
 * @note Size: 0x464
 */
extern "C" void fn_800C5270(XActPush* action, s32 anim, HSD_AObj* animation, u32, f32, f32)
{
	XObjChr* const& player = action->mOwner;
	switch (action->mState) {
	case XActPush::GRABBING:
		if (anim == 0x3E) {
			if (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) {
				PlayPushAnimation(player, 0x3F, 1.0f);
				action->mState = XActPush::HOLDING;
				action->_24    = XActPush::CAPTURE_GRIP;
			}
		} else if (action->mTarget != NULL) {
			const f32 yaw = fn_8008DF34(action->mTarget, &player->mMoveTranslate, action->mTargetFloor, TRUE, NULL, NULL);
			if (__fpclassifyf(yaw) != FP_NAN) {
				PlayPushAnimation(player, 0x3E, 0.0f);
				player->SetRotationY(yaw, 0);
			} else {
				fn_800C5A00(action);
				action->mState = XActPush::IDLE;
			}
		}
		break;

	case XActPush::HOLDING:
		if (action->mMoveDirection == XActPush::PUSH) {
			if (anim == 0x4B) {
				if (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) {
					PlayPushAnimation(player, 0x40, 1.0f);
					action->_24 = XActPush::FOLLOW_GRIP;
				}
			} else if (anim != 0x40) {
				PlayPushAnimation(player, 0x4B, 0.0f);
				action->_24 = XActPush::STOP_TRACKING;
			}
		} else if (action->mMoveDirection == XActPush::PULL) {
			if (anim == 0x4C) {
				if (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) {
					PlayPushAnimation(player, 0x41, 1.0f);
					action->_24 = XActPush::FOLLOW_GRIP;
				}
			} else if (anim != 0x41) {
				PlayPushAnimation(player, 0x4C, 0.0f);
				action->_24 = XActPush::STOP_TRACKING;
			}
		} else if (anim != 0x3F) {
			PlayPushAnimation(player, 0x3F, 0.0f);
			action->_24 = XActPush::STOP_TRACKING;
		}
		break;

	case XActPush::RELEASING:
		if (anim != 0x42)
			PlayPushAnimation(player, 0x42, 0.0f);
		else if (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED))
			StandAfterPush(action, 1.0f);
		break;
	}
}
