#include "game/xact.h"
#include "game/cgame.h"
#include "game/csound.h"
#include "game/evt.h"
#include "game/gmath.h"
#include "game/xchr.h"
#include <sysdolphin/aobj.h>

extern "C" {
u32 CheckStageFlag(s32 stage, u32 mask);
void fn_8009F4F8(CJObj* object, s32 depth, s32* path, f32 x, f32 y, f32 z);
f32 fn_800A2CE4(CJObj* object);
HSD_JObj* fn_800B2764(const CJObj* object, s32 depth, s32* path);
void fn_800B2BD0(XObjPlug* plug, BOOL resetJoint);
CVec fn_800BAD80(CJObj* object, s32 depth, s32* path);
void fn_800BB3D0(CXObj* object, s32 depth, s32* path, f32 angle);
void fn_800C7810(CJObj* object, s32 depth, s32* path, const Vec& position);
void fn_800C9B74(HSD_JObj* joint, f32 angle);
void fn_800C9C34(XObj* object);
void fn_800C9D54(XActJump* action, f32 strength);
Vec fn_800D5190(const XAction* action);
void PSMTXRotRad(Mtx matrix, char axis, f32 angle);

// Single-joint paths read by the retail ladder animations.
extern s32 lbl_80660194, lbl_80660198, lbl_8066019C, lbl_806601A0, lbl_806601A4;
extern s32 lbl_806601A8, lbl_806601AC, lbl_806601B0, lbl_806601B4, lbl_806601B8;
extern s32 lbl_806601BC, lbl_806601C0, lbl_806601C4, lbl_806601C8, lbl_806601CC;
extern s32 lbl_806601D0, lbl_806601D4, lbl_806601D8, lbl_806601DC, lbl_806601E0, lbl_806601E4;
}

static inline void SetLadderAnimation(XObjChr* player, s32 id, f32 blend, BOOL force = FALSE, f32 startFrame = 0.0f)
{
	player->SetAnim(id, force, NULL, NULL, NULL, startFrame, 1.0f, blend, 10.0f);
}

static inline bool LadderAnimationFinished(const HSD_AObj* animation)
{
	return (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) != 0;
}

static inline void SnapToLadderJoint(XObjChr* const& player, s32 jointPath, s32 resetPath)
{
	player->SetPos(fn_8007E7C8(player, 1, &jointPath), 0);
	fn_800C9C34(player);
	fn_8009F4F8(player, 1, &resetPath, 0.0f, 0.0f, 0.0f);
}

static inline void ResetPlugForLadder(XObjChr* const& player, bool ready)
{
	if (CheckStageFlag(lbl_8025C400.mStage, 1) && player->mPlug._D3C != 0 && ready) {
		fn_800B2BD0(&player->mPlug, TRUE);
		fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), 0x37, 255);
	}
}

static inline void RememberLadderApproach(XActLadder* action, f32 forward)
{
	const XObjChr* player = action->mOwner;
	const XObj* target    = action->mTarget;
	Vec position          = { player->mMoveTranslate.x, 0.0f, player->mMoveTranslate.z };
	Vec anchor            = { target->mMoveTranslate.x, 0.0f, target->mMoveTranslate.z };
	Vec offset            = { 0.0f, 0.0f, forward };
	Mtx rotation;
	PSMTXRotRad(rotation, 'y', target->mMoveRotate.y);
	PSMTXMultVec(rotation, &offset, &offset);
	PSVECAdd(&anchor, &offset, &anchor);

	action->mApproachAnchor   = anchor;
	action->mApproachDistance = PSVECDistance(&anchor, &position);
	action->mApproachYaw      = (f32)atan2(position.x - anchor.x, position.z - anchor.z);
}

static inline void TrackLadderAnchor(XActLadder* action)
{
	const XObj* target  = action->mTarget;
	const CVec movement = target->mMoveTranslate - target->_264;
	action->mApproachAnchor.x += movement.x;
	action->mApproachAnchor.z += movement.z;
}

static inline void AdvanceLadderApproach(XActLadder* action, u32 frames, f32 speed)
{
	XObjChr* const& player = action->mOwner;
	if (action->mApproachDistance > 0.0f) {
		action->mApproachDistance -= speed * frames;
		if (action->mApproachDistance < 0.0f)
			action->mApproachDistance = 0.0f;
		player->SetTranslateX(action->mApproachAnchor.x + action->mApproachDistance * (f32)sin(action->mApproachYaw), 0);
		player->SetTranslateZ(action->mApproachAnchor.z + action->mApproachDistance * (f32)cos(action->mApproachYaw), 0);
	} else {
		player->SetTranslateX(action->mApproachAnchor.x, 0);
		player->SetTranslateZ(action->mApproachAnchor.z, 0);
	}
}

static inline f32 LadderFloorClearance(const XObjChr* player)
{
	return player->_146D8 ? player->mMoveTranslate.y - player->_790 : 0.0f;
}

static inline void StandAfterLadder(XActLadder* action)
{
	XObjChr* player = action->mOwner;
	SetLadderAnimation(player, 0x11, 0.0f);
	player->_A2C   = 3;
	action->mState = XActLadder::IDLE;
}

static inline s32 LadderExitAnimation(s32 current, s32 first)
{
	if (current == 0x67 || current == 0x6A || current == 0x6C)
		return first;
	if (current == 0x68 || current == 0x69 || current == 0x6B)
		return first + 1;
	return -1;
}

/**
 * @note Address: 0x800C7BC4
 * @note Size: 0x1FB0
 */
extern "C" void fn_800C7BC4(XActLadder* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32)
{
	XObjChr* const& player = action->mOwner;
	switch (action->mState) {
	case XActLadder::MOUNT_FROM_BOTTOM:
	case XActLadder::MOUNT_FROM_TOP: {
		const bool fromTop  = action->mState == XActLadder::MOUNT_FROM_TOP;
		const s32 mountAnim = fromTop ? 0x6D : 0x66;
		if (anim != mountAnim) {
			SetLadderAnimation(player, mountAnim, 0.0f);
			if (action->mTarget != NULL) {
				const f32 targetYaw = action->mTarget->mMoveRotate.y;
				player->SetRotationY(WrapAngle(fromTop ? targetYaw : PI + targetYaw), 0);
				RememberLadderApproach(action, fromTop ? -1.5f : 4.0f);
			}
		} else if (LadderAnimationFinished(animation)) {
			if (fromTop) {
				SnapToLadderJoint(player, lbl_8066019C, lbl_806601A0);
				player->SetRotationY(PI + player->mMoveRotate.y, 0);
				s32 path = lbl_806601A4;
				fn_800BB3D0(player, 1, &path, 0.0f);
			} else {
				SnapToLadderJoint(player, lbl_80660194, lbl_80660198);
			}
			SetLadderAnimation(player, fromTop ? 0x68 : 0x67, 1.0f);
			action->mState = XActLadder::CLIMBING;
		} else {
			if (action->mTarget != NULL) {
				TrackLadderAnchor(action);
				if (!fromTop || (action->mApproachDistance > 0.0f && frame > 20.0f))
					AdvanceLadderApproach(action, frames, 0.2f);
			}
			ResetPlugForLadder(player, frame >= (fromTop ? 50.0f : 25.0f));
		}
		return;
	}

	case XActLadder::MOUNT_FROM_LEDGE:
		if (anim != 0x87) {
			if (action->mTarget != NULL) {
				if (action->mTarget->mFloors[action->mTargetFloor].mId == 0) {
					const Vec anchor = fn_800D5190(action);
					const f32 yaw    = (f32)atan2(anchor.x - player->mMoveTranslate.x, anchor.z - player->mMoveTranslate.z);
					player->SetRotationY(PI + yaw, 0);
				} else {
					player->SetRotationY(action->mTarget->mMoveRotate.y, 0);
				}

				// Sample the last pose so the root can be offset before playing the grab.
				SetLadderAnimation(player, 0x87, 1.0f, TRUE);
				const f32 lastFrame = fn_800A2CE4(player);
				SetLadderAnimation(player, 0x87, 1.0f, TRUE, lastFrame);
				player->UpdateAnim(0);

				s32 path          = lbl_806601A8;
				const CVec joint  = fn_8007E7C8(player, 1, &path);
				const CVec offset = joint - player->mMoveTranslate;
				player->SetTranslateX(player->mMoveTranslate.x - offset.x, 0);
				player->SetTranslateZ(player->mMoveTranslate.z - offset.z, 0);
				player->SetTranslateY(action->mTarget->_77C, 0);
				SetLadderAnimation(player, 0x87, 1.0f, TRUE);
				RememberLadderApproach(action, -1.0f);
			}
			ResetPlugForLadder(player, true);
		} else if (LadderAnimationFinished(animation)) {
			s32 rotationPath   = lbl_806601AC;
			HSD_JObj* joint    = fn_800B2764(player, 1, &rotationPath);
			const f32 jointYaw = HSD_JObjGetRotationY(joint);
			player->SetRotationY(HSD_JObjGetRotationY(player->mJObj) + jointYaw, 0);
			fn_800C9B74(joint, 0.0f);

			s32 positionPath    = lbl_806601B0;
			const CVec position = fn_8007E7C8(player, 1, &positionPath);
			const CVec offset   = position - player->mMoveTranslate;
			JOBJ_H_ASSERT_TEXT(762, player->mJObj != NULL, "jobj");
			const Vec correction = { -offset.x, offset.y, -offset.z };
			player->SetPos(player->mMoveTranslate + correction, 0);
			fn_800C9C34(player);

			s32 resetPath = lbl_806601B4;
			fn_8009F4F8(player, 1, &resetPath, 0.0f, 0.0f, 0.0f);
			SetLadderAnimation(player, 0x68, 1.0f);
			action->mState         = XActLadder::CLIMBING;
			action->mMoveDirection = 0;
		} else if (action->mTarget != NULL) {
			TrackLadderAnchor(action);
			AdvanceLadderApproach(action, frames, 0.4f);
			player->SetTranslateY(action->mTarget->_77C, 0);
		}
		return;

	case XActLadder::ENTER_CLIMB:
		SetLadderAnimation(player, 0x68, 1.0f);
		action->mState = XActLadder::CLIMBING;
		return;

	case XActLadder::CLIMBING: {
		const bool changingRung = anim >= 0x69 && anim <= 0x6C;
		if (changingRung) {
			if (!LadderAnimationFinished(animation))
				return;

			s32 samplePath = lbl_806601B8;
			CVec offset    = fn_800BAD80(player, 1, &samplePath);
			if (offset.y < 0.0f)
				offset.y = (f32)(s32)(offset.y - 0.5f);
			s32 translatePath = lbl_806601BC;
			fn_800C7810(player, 1, &translatePath, offset);
			SnapToLadderJoint(player, lbl_806601C0, lbl_806601C4);
		}

		const bool firstGrip  = anim == 0x69 || anim == 0x6B;
		const bool secondGrip = anim == 0x6A || anim == 0x6C;
		if (action->mMoveDirection == 1) {
			bool reachedTop = false;
			if (action->mTarget != NULL) {
				s32 path         = changingRung ? lbl_806601C8 : lbl_806601CC;
				const CVec joint = fn_8007E7C8(player, 1, &path);
				reachedTop       = joint.y + 14.0f >= action->mTarget->_6FC[0];
			}
			if (reachedTop) {
				action->mState = XActLadder::LEAVE_AT_TOP;
			} else if (firstGrip || anim == 0x68) {
				SetLadderAnimation(player, 0x6A, 1.0f, TRUE);
			} else if (secondGrip || anim == 0x67) {
				SetLadderAnimation(player, 0x69, 1.0f, TRUE);
			}
		} else if (action->mMoveDirection == -1) {
			if (LadderFloorClearance(player) <= 2.0f) {
				action->mState = XActLadder::LEAVE_AT_BOTTOM;
			} else if (firstGrip || anim == 0x68) {
				SetLadderAnimation(player, 0x6C, 1.0f, TRUE);
			} else if (secondGrip || anim == 0x67) {
				SetLadderAnimation(player, 0x6B, 1.0f, TRUE);
			}
		} else if (firstGrip || secondGrip) {
			SetLadderAnimation(player, firstGrip ? 0x68 : 0x67, 1.0f, TRUE);
		}

		if (action->mDropRequested && action->mState == XActLadder::CLIMBING)
			action->mState = XActLadder::LET_GO;
		return;
	}

	case XActLadder::LEAVE_AT_TOP:
	case XActLadder::LEAVE_AT_BOTTOM: {
		const bool atTop    = action->mState == XActLadder::LEAVE_AT_TOP;
		const s32 firstAnim = atTop ? 0x6E : 0x70;
		if (anim == firstAnim || anim == firstAnim + 1) {
			if (LadderAnimationFinished(animation)) {
				if (atTop)
					SnapToLadderJoint(player, lbl_806601D0, lbl_806601D4);
				else
					SnapToLadderJoint(player, lbl_806601D8, lbl_806601DC);
				StandAfterLadder(action);
				action->mTarget = NULL;
			}
		} else {
			const s32 exitAnim = LadderExitAnimation(anim, firstAnim);
			if (exitAnim >= 0)
				SetLadderAnimation(player, exitAnim, 0.0f);
		}
		return;
	}

	case XActLadder::FORCED_DROP: {
		const s32 dropAnim = LadderExitAnimation(anim, 0x72);
		if (dropAnim >= 0)
			SetLadderAnimation(player, dropAnim, 1.0f, TRUE, 10.0f);
		action->mState = XActLadder::LET_GO;
		// Fall through using the animation sample from the start of the update.
	}
	case XActLadder::LET_GO:
		if (anim == 0x72 || anim == 0x73) {
			if (LadderAnimationFinished(animation)) {
				SnapToLadderJoint(player, lbl_806601E0, lbl_806601E4);
				if (player->GetAttachment() == ATTACHMENT_COPTER) {
					action->mState         = XActLadder::IDLE;
					player->mCopter.mState = XActCopter::DESCEND;
				} else {
					SetLadderAnimation(player, 0x74, 1.0f, TRUE);
					action->mState = XActLadder::FALLING;
				}
				action->mTarget = NULL;
			}
		} else {
			const s32 dropAnim = LadderExitAnimation(anim, 0x72);
			if (dropAnim >= 0)
				SetLadderAnimation(player, dropAnim, 0.0f);
		}
		return;

	case XActLadder::FALLING:
		if (LadderFloorClearance(player) <= 0.0f) {
			if (player->mFallDistance > 30.0f) {
				action->mState = XActLadder::IDLE;
				SetLadderAnimation(player, 0x8E, 1.0f);
				player->mJump.mState = XActJump::HARD_LANDING;
				fn_800C9D54(&player->mJump, player->mFallDistance);
				player->vf12C(1, 255, 0, 0, 0.0f);
				player->vf12C(1, 0, 0, 0, 0.3f);
				fn_80023EE0(reinterpret_cast<CScrnColor*>(lbl_8025C400.mHitFlashColor), 255, 0, 0, 0, 100, 100, 200, 0, 0.3f);
			} else {
				SetLadderAnimation(player, 0x75, 1.0f);
				action->mState = XActLadder::LANDING;
			}
		}
		return;

	case XActLadder::LANDING:
		if (LadderAnimationFinished(animation))
			StandAfterLadder(action);
		return;
	}
}
