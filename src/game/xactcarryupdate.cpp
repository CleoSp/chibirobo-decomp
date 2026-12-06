#include "game/xchr.h"
#include "game/cgame.h"
#include "game/csound.h"
#include "game/globals.h"
#include "game/xobjflags.h"

#include <math.h>

extern "C" {
void PSMTXTrans(Mtx matrix, f32 x, f32 y, f32 z);
f32 fn_800A2D88(CJObj* object);
f32 fn_800A2CE4(CJObj* object);
HSD_JObj* fn_800B2764(const CJObj* object, s32 depth, s32* path);
void fn_800B26EC(CJObj* object, HSD_JObj* joint, Vec* scale);
CVec fn_800621E0(XObj* object);
void fn_800B2BD0(XObjPlug* plug, BOOL resetJoint);
void fn_800176DC(CJObj* object, f32 x, s32 force);
void fn_80017A14(CJObj* object, f32 z, s32 force);
void fn_800D0D3C(HSD_JObj* joint);
f32 fn_800D0DCC(XObj* object);
void fn_800D0E8C(HSD_JObj* joint, MtxPtr matrix);
Vec GetLiftTargetContactOffset(XActLift* action, XObj* target);
void UpdateCarriedObjectPosition(XActLift* action, XObj* target);

extern const s32 lbl_8020A5E8[]; // Squirter animation offset by inventory value.

// Joint indices used by the carry animations. The path names in the models are unresolved.
extern s32 lbl_806600C0, lbl_806600C4, lbl_806600C8, lbl_806600CC;
extern s32 lbl_806600D0, lbl_806600D4, lbl_806600D8, lbl_806600DC;
extern s32 lbl_806600E0, lbl_806600E4, lbl_806600E8, lbl_806600EC;
extern s32 lbl_806600F0, lbl_806600F4, lbl_806600F8, lbl_806600FC;
extern s32 lbl_80660100, lbl_80660104, lbl_80660108, lbl_8066010C;
extern s32 lbl_80660110, lbl_80660114, lbl_80660118, lbl_8066011C;
extern s32 lbl_80660120, lbl_80660124, lbl_80660128, lbl_8066012C;
extern s32 lbl_80660130, lbl_80660134, lbl_80660138, lbl_8066013C;
extern s32 lbl_80660140, lbl_80660144, lbl_80660148, lbl_8066014C;
extern s32 lbl_80660150, lbl_80660154;
}

namespace {
const u64 CARRIED            = 0x0400000000000000ULL;
const u64 CLEAR_CARRY_EFFECT = 0x00800000ULL;
const u32 ANIMATION_DONE     = AOBJ_NO_ANIM | AOBJ_REWINDED;
const s32 ITEM_POOL          = 8;
const s32 PLUG_POOL          = 24;
const s32 MUG_ITEM           = 22;
const s32 SQUIRTER_ITEM      = 56;

HSD_JObj* FindHandJoint(const XObjChr* player, s32 first, s32 second)
{
	s32 path[2] = { first, second };
	return fn_800B2764(player, 2, path);
}

void ScaleFromHandJoint(XActLift* action, XObj* target, s32 first, s32 second)
{
	HSD_JObj* joint = FindHandJoint(action->mOwner, first, second);
	Vec scale;
	fn_800B26EC(action->mOwner, joint, &scale);
	target->SetScale(fn_800621E0(target) * scale, 0);
}

void CopyHandMatrix(XActLift* action, XObj* target, s32 first, s32 second)
{
	HSD_JObj* targetJoint = target->mJObj;
	HSD_JObj* handJoint   = FindHandJoint(action->mOwner, first, second);
	fn_800D0E8C(targetJoint, HSD_JObjGetMtxPtr(handJoint));
}

void SetHeldAnimation(XObj* target, s32 id, BOOL force)
{
	target->SetAnim(id, force, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
}

s32 GetSquirterAnimationOffset(XObjChr* player)
{
	return lbl_8020A5E8[(s16)fn_800DCE70(&player->mParams, SQUIRTER_ITEM)];
}

s32 GetCarriedToolAnimation(XActLift* action)
{
	s32 animId = action->mOwner->mAnimId;
	switch (animId) {
	case 0x895:
		return 1;
	case 0x8AE:
		return 2;
	case 0x8AF:
		return 3;
	case 0x8B7:
		return 5;
	case 0x8C0:
	case 0x8C1:
	case 0x8C2:
	case 0x8C3:
	case 0x8C4:
	case 0x8C5:
		return animId - 0x8C0 + 9;
	case 0x8D2:
		return 17;
	case 0x8D3:
		return 18;
	default:
		if (fn_800D4F0C(action)) {
			return animId == 0xCA ? 3 : 0;
		}
		if (fn_800D4E30(action)) {
			return animId == 0xCA ? 4 : 1;
		}
		return GetSquirterAnimationOffset(action->mOwner) + (animId == 0xCA ? 5 : 1);
	}
}

s32 GetCarriedMugAnimation(const XActLift* action)
{
	if (action->mState == 31) {
		return 4;
	}
	switch (action->mOwner->mAnimId) {
	case 12:
		return 8;
	case 13:
		return 10;
	case 0x88:
		return 9;
	default:
		return 1;
	}
}

void FollowPlugJoint(XActLift* action, XObjPlug* plug, s32 handFirst, s32 handSecond, s32 plugIndex, bool copyZ, CarryMode mode)
{
	CJObj handJoint(FindHandJoint(action->mOwner, handFirst, handSecond));
	CJObj plugJoint(fn_800B2764(plug, 1, &plugIndex));
	JOBJ_H_ASSERT(748, handJoint.mJObj);
	fn_800176DC(&plugJoint, handJoint.mJObj->rotate.x, 0);
	if (copyZ) {
		fn_80017A14(&plugJoint, HSD_JObjGetRotationZ(handJoint.mJObj), 0);
	}
	if (mode == CARRY_FOLLOW || mode == CARRY_FOLLOW_CONNECTED_PLUG) {
		return;
	}

	HSD_AObj* animation = GetAObj(action->mOwner->mJObj);
	const bool done     = (animation->flags & ANIMATION_DONE) != 0;
	const f32 frame     = HSD_AObjGetCurrentFrame(animation);
	switch (mode) {
	case CARRY_CONNECT_PLUG:
		if (done) {
			action->mTarget = NULL;
		} else if (plug->_D3C == 0) {
			if (frame >= 90.0f) {
				plug->_D3C = action->_54 | 0x10000;
				plug->mStatus.mFlags &= ~CARRIED;
			} else if (frame >= 34.0f && action->_54 == 0x200) {
				fn_80017A14(&plugJoint, -40.0f * DEG2RAD, 0);
			}
		}
		break;
	case CARRY_DISCONNECT_PLUG:
		if (done) {
			action->_24 = CARRY_FOLLOW;
		} else if (frame >= 80.0f) {
			fn_80017A14(&plugJoint, 0.0f, 0);
		} else if (plug->_D3C != 0 && frame >= 76.0f) {
			fn_800B2BD0(plug, FALSE);
			plug->mStatus.mFlags |= CARRIED;
		}
		break;
	case CARRY_CONNECT_PLUG_ALT:
		if (done) {
			action->_24 = CARRY_PLUG_WAIT;
		} else if (plug->_D3C == 0 && frame >= 24.0f) {
			plug->_D3C = -1;
		}
		break;
	case CARRY_CONNECT_PLUG_0400:
		if (done) {
			action->_24 = CARRY_FOLLOW_CONNECTED_PLUG;
		} else if (plug->_D3C == 0 && frame >= 24.0f) {
			plug->_D3C = 0x10400;
		}
		break;
	case CARRY_DISCONNECT_PLUG_ALT:
	case CARRY_DISCONNECT_PLUG_0400:
		if (done) {
			action->_24 = CARRY_FOLLOW;
		} else if (plug->_D3C != 0 && frame >= 0.0f) {
			fn_800B2BD0(plug, FALSE);
		}
		break;
	default:
		break;
	}
}

void FinishPuttingDown(XActLift* action, XObj* target)
{
	target->SetTranslateY(action->mOwner->mMoveTranslate.y, 0);
	const f32 radius  = fn_800D0DCC(action->mOwner);
	const f32 height  = action->mOwner->vf114();
	const Vec* origin = &action->mOwner->mMoveTranslate;
	CVec push;
	CVec contact;
	if (target->vfFC(origin, origin, radius, height, &push, &contact, NULL, 0) & 1) {
		const f32 distance = PSVECDistance(&action->mOwner->mMoveTranslate, &contact);
		const f32 sinYaw   = sin(action->mOwner->mMoveRotate.y);
		target->SetTranslateX(distance * sinYaw + target->mMoveTranslate.x, 0);
		const f32 cosYaw = cos(action->mOwner->mMoveRotate.y);
		target->SetTranslateZ(distance * cosYaw + target->mMoveTranslate.z, 0);
	}

	CSound* sound = reinterpret_cast<CSound*>(&lbl_8025C400.mSound);
	if (target->GetPool() == PLUG_POOL) {
		fn_8001E904(sound, 0x39, 255);
	} else if (target->GetPool() != ITEM_POOL) {
		fn_8001E904(sound, GetMaterialSoundId(target->mFloors[0].mType >> 8), 255);
	}
	target->mStatus.mFlags &= ~CARRIED;
	action->mTarget = NULL;
}
} // namespace

/**
 * @note Address: 0x800CECFC
 * @note Size: 0x2040
 */
extern "C" void fn_800CECFC(XActLift* action, s32)
{
	XObj* target = action->mTarget;
	if (action->_24 == CARRY_IDLE || target == NULL || !(target->mStatus.mFlags & 1)) {
		return;
	}
	const f32 frame    = fn_800A2D88(action->mOwner);
	const f32 endFrame = fn_800A2CE4(action->mOwner);
	switch (action->_24) {
	case CARRY_START_PICKUP: {
		target->mStatus.mFlags |= CARRIED;
		const CVec hand = GetPlayerCarryJointWorldPosition(action->mOwner);
		action->mCarryOffset.Set(target->mMoveTranslate - hand);
		action->mCarryYawOffset = target->mMoveRotate.y - action->mOwner->mMoveRotate.y;

		const CVec blendHand = GetPlayerCarryJointWorldPosition(action->mOwner);
		target->SetPos(blendHand - action->mCarryOffset * (1.0f - frame / endFrame), 0);
		if (target->GetPool() == PLUG_POOL) {
			action->mCarryYawOffset = 0.0f;
			target->SetRotateY(action->mOwner->mMoveRotate.y + action->mCarryYawOffset, 6.0f * DEG2RAD);
			target->SetRotationX(0.0f, 0);
			fn_800B2BD0(static_cast<XObjPlug*>(target), TRUE);
		}
		if (target->GetPool() == ITEM_POOL && target->GetObjFlags() == MUG_ITEM) {
			action->mCarryYawOffset = 0.0f;
			target->SetRotateY(action->mOwner->mMoveRotate.y + action->mCarryYawOffset, 6.0f * DEG2RAD);
		}
		action->_24 = CARRY_BLEND_PICKUP;
		// The first pickup frame uses both the placement above and this blend.
	}
	case CARRY_BLEND_PICKUP: {
		const CVec contact(GetLiftTargetContactOffset(action, target));
		f32 blend = 2.0f * (frame / endFrame);
		if (blend > 1.0f) {
			blend = 1.0f;
		}
		const CVec hand = GetPlayerCarryJointWorldPosition(action->mOwner);
		target->SetPos(hand + action->mCarryOffset * (1.0f - blend) - contact * blend, 0);
		break;
	}
	case CARRY_FINISH_PICKUP:
	case CARRY_FINISH_PICKUP_ALT: {
		const bool alternate = action->_24 == CARRY_FINISH_PICKUP_ALT;
		if (fn_800D4F0C(action) || fn_800D4E30(action) || fn_800D4C78(action)) {
			if (alternate) {
				CopyHandMatrix(action, target, lbl_80660138, lbl_8066013C);
			} else {
				CopyHandMatrix(action, target, lbl_806600C0, lbl_806600C4);
			}
			if (fn_800D4E30(action)) {
				SetHeldAnimation(target, 4, TRUE);
			} else if (fn_800D4C78(action)) {
				SetHeldAnimation(target, GetSquirterAnimationOffset(action->mOwner) + 5, TRUE);
			}
		} else {
			UpdateCarriedObjectPosition(action, target);
			if (alternate) {
				ScaleFromHandJoint(action, target, lbl_80660140, lbl_80660144);
			} else {
				ScaleFromHandJoint(action, target, lbl_806600C8, lbl_806600CC);
				action->mCarryYawOffset = 0.0f;
				target->SetRotationY(action->mOwner->mMoveRotate.y + action->mCarryYawOffset, 0);
			}
			if (fn_800D4D54(action)) {
				SetHeldAnimation(target, alternate ? 3 : 2, FALSE);
			}
		}
		break;
	}
	case CARRY_FOLLOW:
		if (target->mStatus.mFlags & CLEAR_CARRY_EFFECT) {
			target->mStatus.mFlags &= ~CLEAR_CARRY_EFFECT;
			target->vfDC(FALSE, 0);
		}
		if (fn_800D4F0C(action) || fn_800D4E30(action) || fn_800D4C78(action)) {
			CopyHandMatrix(action, target, lbl_806600D0, lbl_806600D4);
			SetHeldAnimation(target, GetCarriedToolAnimation(action), FALSE);
		} else {
			target->SetRotationY(action->mOwner->mMoveRotate.y + action->mCarryYawOffset, 0);
			UpdateCarriedObjectPosition(action, target);
			if (fn_800D4FE8(action)) {
				FollowPlugJoint(action, static_cast<XObjPlug*>(target), lbl_806600D8, lbl_806600DC, lbl_806600E0, true, CARRY_FOLLOW);
			} else if (fn_800D4D54(action)) {
				SetHeldAnimation(target, GetCarriedMugAnimation(action), FALSE);
			}
		}
		break;
	case CARRY_PUT_DOWN:
		UpdateCarriedObjectPosition(action, target);
		if (fn_800A2D88(action->mOwner) >= 24.0f) {
			FinishPuttingDown(action, target);
		}
		break;
	case CARRY_CONNECT_PLUG:
	case CARRY_DISCONNECT_PLUG:
	case CARRY_CONNECT_PLUG_ALT:
	case CARRY_DISCONNECT_PLUG_ALT:
	case CARRY_CONNECT_PLUG_0400:
	case CARRY_FOLLOW_CONNECTED_PLUG:
	case CARRY_DISCONNECT_PLUG_0400: {
		const CarryMode mode = (CarryMode)action->_24;
		UpdateCarriedObjectPosition(action, target);
		if (target->GetPool() != PLUG_POOL) {
			break;
		}
		XObjPlug* plug = static_cast<XObjPlug*>(target);
		switch (mode) {
		case CARRY_CONNECT_PLUG:
			FollowPlugJoint(action, plug, lbl_806600E4, lbl_806600E8, lbl_806600EC, false, mode);
			break;
		case CARRY_DISCONNECT_PLUG:
			FollowPlugJoint(action, plug, lbl_806600F0, lbl_806600F4, lbl_806600F8, false, mode);
			break;
		case CARRY_CONNECT_PLUG_ALT:
			FollowPlugJoint(action, plug, lbl_806600FC, lbl_80660100, lbl_80660104, false, mode);
			break;
		case CARRY_DISCONNECT_PLUG_ALT:
			FollowPlugJoint(action, plug, lbl_80660108, lbl_8066010C, lbl_80660110, false, mode);
			break;
		case CARRY_CONNECT_PLUG_0400:
			FollowPlugJoint(action, plug, lbl_80660114, lbl_80660118, lbl_8066011C, true, mode);
			break;
		case CARRY_FOLLOW_CONNECTED_PLUG:
			FollowPlugJoint(action, plug, lbl_80660120, lbl_80660124, lbl_80660128, true, mode);
			break;
		case CARRY_DISCONNECT_PLUG_0400:
			FollowPlugJoint(action, plug, lbl_8066012C, lbl_80660130, lbl_80660134, true, mode);
			break;
		default:
			break;
		}
		break;
	}
	case CARRY_COLLECT_ITEM:
	case CARRY_RELEASE_ITEM:
		if (target->GetPool() == ITEM_POOL) {
			if (action->_24 == CARRY_COLLECT_ITEM) {
				SetOrAddInventoryItemCount(&lbl_8025C400.mPlayer->mParams.mInventory, target->GetObjFlags(), 1, TRUE);
			}
			static_cast<XObjItem*>(target)->SetFlag();
		}
		target->Release();
		action->mTarget = NULL;
		break;
	case CARRY_USE_HAND_MATRIX:
	case CARRY_USE_HAND_MATRIX_ALT: {
		const Vec contact = GetLiftTargetContactOffset(action, target);
		Mtx offset;
		PSMTXTrans(offset, contact.x, -contact.y, contact.z);
		HSD_JObj* handJoint = FindHandJoint(action->mOwner, lbl_80660148, lbl_8066014C);
		Mtx transform;
		PSMTXConcat(HSD_JObjGetMtxPtr(handJoint), offset, transform);
		fn_800D0E8C(target->mJObj, transform);
		Vec value;
		HSD_MtxGetTranslate(transform, &value);
		target->SetPos(value, 0);
		HSD_MtxGetScale(transform, &value);
		target->SetScale(value, 0);
		break;
	}
	case CARRY_CLEAR_HAND_MATRIX:
		fn_800D0D3C(target->mJObj);
		action->mCarryYawOffset = 0.0f;
		target->SetRotationY(action->mOwner->mMoveRotate.y + action->mCarryYawOffset, 0);
		UpdateCarriedObjectPosition(action, target);
		ScaleFromHandJoint(action, target, lbl_80660150, lbl_80660154);
		action->_24 = CARRY_FOLLOW;
		break;
	case CARRY_RELEASE_AFTER_ANIMATION:
		if (GetAObj(target->mJObj)->flags & ANIMATION_DONE) {
			target->Release();
			action->mTarget = NULL;
		}
		break;
	default:
		break;
	}
}
