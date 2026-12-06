#include "game/xchr.h"
#include "game/xactpoppercharge.h"
#include "game/ccamera.h"
#include "game/evt.h"
#include "game/globals.h"
#include "game/video.h"
extern "C" {
#include <dolphin/pad.h>
#include <dolphin/mtx/vec.h>
}

extern "C" void PSMTXRotRad(Mtx matrix, char axis, f32 angle);
extern "C" void fn_800A2E88(XObj* player, BOOL hidden);
extern "C" void fn_800D3D70(Params* params, f32 battery);
extern "C" void fn_800D7380(XObjPopper* object);
extern "C" void fn_800D744C(XObjPopper* object);
extern "C" u8 fn_800D749C(XObjPopper* object);
extern "C" void fn_800D74B0(XObjPopper* object);
extern "C" void fn_800D7500(XObjPopper* object);
extern "C" void fn_800D7550(XObjPopper* object);
extern "C" void fn_800D75F8(XObjPopper* object);

static inline Vec PopperCameraOffset(const CCamera& camera)
{
	Mtx yaw, pitch, direction;
	PSMTXRotRad(yaw, 'y', camera.mAngle.y);
	PSMTXRotRad(pitch, 'x', camera.mAngle.x);
	PSMTXConcat(yaw, pitch, direction);

	Vec offset = { 1.08759701f, -1.05623496f, 4.97891188f };
	PSMTXMultVec(direction, &offset, &offset);
	return offset;
}

static inline s32 CountActivePopperShots(const XActPopper& action)
{
	s32 active = 0;
	for (s32 i = 0; i < ARRAY_SIZE(action.mShot); ++i) {
		if (action.mShot[i].mActive) {
			++active;
		}
	}
	return active;
}

static inline f32 PopperAimDifference(f32 angle, f32 aim)
{
	f32 difference = WrapAngle(angle - aim);
	return difference > PI ? TWO_PI - difference : difference;
}

static inline void SetPopperPlayerAnim(XObjChr* player, s32 id, f32 blend)
{
	player->SetAnim(id, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, blend, 10.0f);
}

/**
 * @note Address: 0x800C0090
 * @note Size: 0x150C
 */
extern "C" void fn_800C0090(XActPopper* action, s32 animationId, const HSD_AObj* animation, u32 frames, f32, f32)
{
	XObjChr* player          = action->mOwner;
	XObjPopper* popper       = &player->mPopperObj;
	XActPopperCharge& charge = action->mCharge;
	CSound* sound            = (CSound*)&lbl_8025C400.mSound;
	CParticle* particles     = (CParticle*)lbl_8025C400.mParticle;
	const CCamera& camera    = *(CCamera*)lbl_8025C400.mCamera;
	bool hasRangeUpgrade     = fn_800DCD30(player->mParams.mInventory.mItems, 0x36) >= 0;
	bool hasChargeUpgrade    = fn_800DCD30(player->mParams.mInventory.mItems, 0x35) >= 0;

	if (player->GetAttachment() == 2) {
		CPad pad(0);
		if ((pad.mPad->mButton & PAD_BUTTON_A) && hasChargeUpgrade && popper->mAnimId == 4 && lbl_8025C400._5D080 == NULL
		    && !(lbl_8025C400.mStatus.mFlags & 0x400ULL) && player->mLift.mState == 0 && player->mHang.mState == 0
		    && player->mJump.mState == 0 && player->mLadder.mState == 0 && player->mRope.mState == 0 && player->mPush.mState == 0
		    && player->mTumble.mState == 0) {
			if (lbl_8025C400.mStatus.mFlags & 0x20ULL) {
				action->mState = XActPopper::IDLE;
				charge.Reset();
			} else {
				Vec position;
				if (lbl_8025C400.mStatus.mFlags & 0x100ULL) {
					position = camera.mEye + PopperCameraOffset(camera);
				} else {
					s32 muzzleJointPath[] = { 0, 1, 0, 0 };
					position              = fn_8007E7F4(popper, ARRAY_SIZE(muzzleJointPath), muzzleJointPath);
				}
				charge.mActive = TRUE;
				charge.mPos    = position;
				if (charge.mGen == NULL) {
					charge.mGen = particles->Create(0x10051, 0, charge.mJoint, TRUE);
				}
				if (!fn_8001E6C8(sound, 0x186)) {
					fn_8001E904(sound, 0x186, 255);
				}
				if (charge.mAmount >= 0.5f) {
					action->mState = XActPopper::CHARGING;
				}
			}
		} else {
			if (action->mState == XActPopper::CHARGING) {
				action->mState = charge.mAmount >= 1.0f ? XActPopper::CHARGED_SHOT : XActPopper::IDLE;
			}
			charge.Reset();
		}
	}

	action->mShotStrength = 0.0f;
	switch (action->mState) {
	case XActPopper::DRAW:
		if (animationId != 0x81F) {
			SetPopperPlayerAnim(player, 0x81F, 0.0f);
			fn_800D75F8(popper);
			break;
		}
		if (!(animation->flags & (AOBJ_REWINDED | AOBJ_NO_ANIM))) {
			break;
		}
		fn_800A2E88(player, TRUE);
		action->mState = XActPopper::DRAW_FINISH;
		// fall through
	case XActPopper::DRAW_FINISH:
		if (animationId != 0x821) {
			SetPopperPlayerAnim(player, 0x821, 0.0f);
			fn_800D7500(popper);
		} else if (animation->flags & (AOBJ_REWINDED | AOBJ_NO_ANIM)) {
			SetPopperPlayerAnim(player, 0x822, 1.0f);
			fn_800D7380(popper);
			action->mState = XActPopper::IDLE;
		}
		break;

	case XActPopper::RETURN_TO_READY:
		if (animationId != 0x822) {
			SetPopperPlayerAnim(player, 0x822, 1.0f);
			fn_800D7380(popper);
		}
		action->mState = XActPopper::IDLE;
		break;

	case XActPopper::REPEAT_SHOT: {
		s32 limit = GetPopperParameter(3);
		if (CountActivePopperShots(*action) < limit) {
			popper->SetAnim(4, TRUE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
			popper->UpdateAnim(0);
			action->mState        = XActPopper::QUICK_SHOT;
			action->mShotStrength = (s32)GetPlayerActionParameter(30) / 100.0f;
		}
		// fall through
	}
	case XActPopper::CHARGED_SHOT:
	case XActPopper::QUICK_SHOT: {
		if (animationId == 0x823 && action->mShotStrength == 0.0f) {
			if (animation->flags & (AOBJ_REWINDED | AOBJ_NO_ANIM)) {
				SetPopperPlayerAnim(player, 0x822, 1.0f);
				fn_800D7380(popper);
				action->mState = XActPopper::IDLE;
			}
			break;
		}
		if (action->mState != XActPopper::CHARGED_SHOT) {
			action->mState = XActPopper::WAIT_FOR_SHOT;
		}

		s32 limit = GetPopperParameter(3);
		if (CountActivePopperShots(*action) < limit) {
			fn_800D74B0(popper);
			bool charged = action->mState == XActPopper::CHARGED_SHOT;
			if (action->mShotStrength == 0.0f) {
				action->mShotStrength = (s32)GetPlayerActionParameter(charged ? 31 : 30) / 100.0f;
			}

			CVec position;
			if (lbl_8025C400.mStatus.mFlags & 0x100ULL) {
				position = camera.mEye + PopperCameraOffset(camera);
			} else {
				s32 muzzleJointPath[] = { 0, 1, 0, 0 };
				position              = fn_8007E7F4(popper, ARRAY_SIZE(muzzleJointPath), muzzleJointPath);
			}
			f32 yaw, pitch;
			if (lbl_8025C400.mStatus.mFlags & 0x100ULL) {
				yaw   = camera.mAngle.y;
				pitch = camera.mAngle.x;
			} else {
				yaw   = player->mMoveRotate.y;
				pitch = 0.0f;
			}
			f32 chargeVariant = charged ? 3.0f : 1.0f;
			f32 speed         = (s32)GetPopperParameter(2) / 10.0f;
			f32 range         = (s32)GetPopperParameter(hasRangeUpgrade) / 10.0f;
			XObj* target      = NULL;
			for (s32 i = 0; i < lbl_8025C400.mObjectCount; ++i) {
				XObj* object = lbl_8025C400.GetObject(i);
				u64 flags    = object->mStatus.mFlags;
				if (!(flags & 1ULL) || !(flags & 0x10000ULL) || !(flags & 0x100ULL) || (flags & 0x40000ULL) || (flags & 0x100000ULL)) {
					continue;
				}

				f32 offset = object->vf114() * 0.5f;
				CVec aim   = fn_800C159C(object->mMoveTranslate, offset);
				f32 dx     = aim.x - position.x;
				f32 dz     = aim.z - position.z;
				if (PopperAimDifference((f32)atan2(dx, dz), yaw) > THIRD_PI) {
					continue;
				}

				f32 dy             = aim.y - position.y;
				f32 elevation      = (f32)atan2(sqrtf(dx * dx + dz * dz), sqrtf(dy * dy));
				f32 candidatePitch = dy < 0.0f ? HALF_PI - elevation : elevation - HALF_PI;
				if (PopperAimDifference(candidatePitch, pitch) > 0.5235988f) {
					continue;
				}

				f32 distance = PSVECDistance(&position, &object->mMoveTranslate);
				if (target == NULL) {
					if (distance < range) {
						target = object;
					}
				} else if (distance < PSVECDistance(&position, &target->mMoveTranslate)) {
					target = object;
				}
			}

			if (player->_158A4) {
				f32 battery = player->mParams.mBattery - action->mShotStrength;
				if (battery < 0.0f) {
					battery = 0.0f;
				}
				fn_800D3D70(&player->mParams, battery);
			}

			s32 kind = fn_8009C1BC(&player->mAttachments, 2);
			for (s32 i = 0; i < ARRAY_SIZE(action->mShot); ++i) {
				if (!action->mShot[i].mActive) {
					fn_800C2A14(&action->mShot[i], &position, kind, target, yaw, pitch, chargeVariant, speed, range, action->mShotStrength);
					break;
				}
			}
		}
		charge.Reset();
		action->mState = XActPopper::WAIT_FOR_SHOT;
		break;
	}

	case XActPopper::WAIT_FOR_SHOT:
		if (!fn_800D749C(popper)) {
			fn_800D7380(popper);
			action->mState = XActPopper::IDLE;
		}
		break;

	case XActPopper::PUT_AWAY:
		if (animationId != 0x824) {
			SetPopperPlayerAnim(player, 0x824, 1.0f);
			fn_800D744C(popper);
			break;
		}
		if (!(animation->flags & (AOBJ_REWINDED | AOBJ_NO_ANIM))) {
			break;
		}
		fn_800A2E88(player, FALSE);
		action->mState = XActPopper::PUT_AWAY_FINISH;
		// fall through
	case XActPopper::PUT_AWAY_FINISH:
		if (animationId != 0x820) {
			SetPopperPlayerAnim(player, 0x820, 1.0f);
			fn_800D7550(popper);
			fn_800A2E88(player, FALSE);
		} else if (animation->flags & (AOBJ_REWINDED | AOBJ_NO_ANIM)) {
			SetPopperPlayerAnim(player, 0x11, 0.0f);
			player->_A2C   = 3;
			action->mState = XActPopper::IDLE;
		}
		break;
	}

	for (s32 i = 0; i < ARRAY_SIZE(action->mShot); ++i) {
		fn_800C186C(&action->mShot[i], frames);
	}

	if (charge.mActive) {
		if (charge.mAmount < 1.0f) {
			charge.mAmount += (1.0f / FRAME_RATE) * frames;
			if (charge.mAmount > 1.0f) {
				charge.mAmount = 1.0f;
			}
		}
		if (charge.mGen != NULL || charge.mChargeGen != NULL) {
			HSD_JObjSetTranslate(charge.mJoint, &charge.mPos);
		}
		if (charge.mAmount == 1.0f) {
			if (charge.mChargeGen == NULL) {
				charge.mChargeGen = particles->Create(0x1005C, 0, charge.mJoint, TRUE);
			}
			if (!fn_8001E6C8(sound, 0x18B)) {
				fn_8001E904(sound, 0x18B, 255);
			}
		}
	} else {
		charge.mAmount = 0.0f;
	}
}
