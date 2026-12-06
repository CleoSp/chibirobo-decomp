#include "game/xchr.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/csound.h"
#include "game/globals.h"
#include "game/stagedata.h"
#include "game/xobjflags.h"
#include "game/video.h"

#include <math.h>

extern "C" {
CVec fn_8008C274(XObj* object, s32 floorIndex, const Vec* offset);
void fn_8009F4F8(CJObj* object, s32 depth, s32* path, f32 x, f32 y, f32 z);
CVec fn_800A2C48(const Vec& value);
f32 fn_800A2D88(CJObj* object);
void fn_800B1B70(XAction* action, XObj* target);
f32 fn_800B20CC(const Vec* from, const Vec* to);
s32 fn_800B24DC(const XObj* object);
void fn_800B2518(XObj* object, u64 mask);
HSD_JObj* fn_800B2764(const CJObj* object, s32 depth, s32* path);
void fn_800B2BD0(XObjPlug* plug, BOOL resetJoint);
XObj* fn_800B3154(const CGame* game, s32 index);
Vec fn_800B4F68(void* object, HSD_JObj* joint);
void fn_800B503C(XActLift* action, s32 pose);
void fn_800B5044(XActLift* action, s32 state);
void fn_800B504C(CGame* game, const void* script, void* context, u32 first, u32 second);
void fn_800C9C34(XObj* object);
void fn_80025EDC(CXObj* object, f32 value, s32 force);
void fn_8002608C(CXObj* object, f32 value, s32 force);
BOOL fn_800CE354(const XActLift* action, const Vec* point, f32 radius, f32 height, BOOL useTool, BOOL contactEvent, BOOL tryOtherObjects,
                 Vec* outContact);
HSD_Generator* fn_800D3A5C(CGame* game, u32 bank, u32 id, s32 status, const Vec& position, BOOL keep);
Vec fn_800D3AF0(void* object, HSD_JObj* joint);
HSD_Generator* fn_800D3BA4(CGame* game, u32 bank, u32 id, s32 status, const Vec& position, const Vec& scale, BOOL keep);
Vec fn_800D3C00(CJObj* object);
s32 fn_800D3CB8(Params* stats, s16 id, s32 amount);
bool fn_800D3CDC(XObj* object);
XObj* fn_800D3D0C(CGame* game, s16 index);
void fn_800D3D70(Params* stats, f32 battery);
void fn_800D3DB4(CGame* game, u32 mask);
void fn_800D3DD4(CGame* game, Vec* position, f32 pitch, f32 yaw, f32 arg1, f32 arg2);
Vec fn_800D3DF8(CJObj* object);
void fn_800D3EB0(CGame* game, f32 a, f32 b, f32 c, f32 d);
void fn_800D3EC4(XObj* object);
CXObj* fn_800D3F14(CXObj* object, HSD_JObj* joint);
f32 fn_800D4250(CXObj* object);
void fn_800D4294(XObjChr* player, s32 animation, f32 blend);
void fn_800D4998(XAction* action);
void fn_800D9A7C(XObjPlug* object, f32 speed);
s32 GetInventoryCountByIndex(Params* params, u32 index);
s32 GetObjectItemId(XObj* object);
bool IsEventScriptActive(const CGame* game);
u8 IsLiftActionState(const XActLift* action, s32 state);
void psSetUserFunc(HSD_Generator* generator, HSD_PSUserFunc* callbacks);

extern s32 lbl_806600A0, lbl_806600A4, lbl_806600A8, lbl_806600AC;
extern s32 lbl_806600B0, lbl_806600B4, lbl_806600B8, lbl_806600BC;
extern s32 lbl_8065D6A0, lbl_8065D6A4;
// The squirter pose table is followed by three five-entry toothbrush joint paths.
extern const s32 lbl_8020A5E8[];
extern HSD_PSUserFunc lbl_80228270;
}

namespace {
enum LiftState {
	LIFT_IDLE                    = 0,
	LIFT_REACH                   = 1,
	LIFT_HOLD_STILL              = 2,
	LIFT_RAISE                   = 3,
	LIFT_CARRY                   = 4,
	LIFT_WAIT_FOR_PICKUP_SCRIPT  = 5,
	LIFT_PUT_DOWN                = 6,
	LIFT_CONNECT_PLUG            = 7,
	LIFT_CONNECT_PLUG_FOR_POWER  = 8,
	LIFT_CONNECT_PLUG_0400       = 9,
	LIFT_CONNECT_ANIMATION       = 10,
	LIFT_UNPLUG                  = 11,
	LIFT_WAIT_FOR_POWER          = 12,
	LIFT_USE_POWER               = 13,
	LIFT_STOP_POWER              = 14,
	LIFT_POWER_0400              = 15,
	LIFT_POWER_0400_ANIMATION    = 16,
	LIFT_UNPLUG_0400             = 17,
	LIFT_STOP_POWER_0400         = 18,
	LIFT_COLLECT_ITEM            = 19,
	LIFT_LOAD_ATTACHMENT         = 20,
	LIFT_WAIT_FOR_ATTACHMENT     = 21,
	LIFT_EQUIP_ATTACHMENT        = 22,
	LIFT_PUT_AWAY_ATTACHMENT     = 23,
	LIFT_LOAD_ATTACHMENT_ALT     = 24,
	LIFT_WAIT_FOR_ATTACHMENT_ALT = 25,
	LIFT_EQUIP_ATTACHMENT_ALT    = 26,
	LIFT_BRUSH_START             = 27,
	LIFT_BRUSH_FIRST_CONTACT     = 28,
	LIFT_SPOON_START             = 29,
	LIFT_SPOON_STRIKE            = 30,
	LIFT_MUG_USE                 = 31,
	LIFT_MUG_WAIT                = 32,
	LIFT_MUG_FINISH              = 33,
	LIFT_COLLECT_ATTACHMENT      = 34,
	LIFT_SQUIRTER_START          = 35,
	LIFT_SQUIRTER_ACTIVE         = 36,
};

const u64 CARRIED_FLAG         = 0x0400000000000000ULL;
const u64 ATTACHMENT_ITEM_FLAG = 0x0000400000000000ULL;
const u64 PICKUP_SCRIPT_FLAG   = 0x0000010000000000ULL;
const s32 ITEM_POOL            = 8;
const s32 SQUIRTER_ITEM        = 56;
const s32 CARRY_ANIM           = 8;
const s32 STAND_ANIM           = 17;

inline bool AnimationEnded(const HSD_AObj* animation)
{
	return (animation->flags & (AOBJ_NO_ANIM | AOBJ_REWINDED)) != 0;
}

inline void PlayLiftAnimation(XObj* object, s32 id, BOOL force = FALSE, f32 blend = 0.0f)
{
	object->SetAnim(id, force, NULL, NULL, NULL, 0.0f, 1.0f, blend, 10.0f);
}

inline CParticle* LiftParticles()
{
	return reinterpret_cast<CParticle*>(lbl_8025C400.mParticle);
}

inline void PlayLiftSound(s32 effect)
{
	fn_8001E904(reinterpret_cast<CSound*>(&lbl_8025C400.mSound), effect, 255);
}

bool HasRoomForLiftItem(XObj* object)
{
	const s16 id   = GetObjectItemId(object);
	Params* player = GetPlayerParamsByIndex(&lbl_8025C400, 0);
	const s32 slot = fn_800DCD30(player->mInventory.mItems, id);
	return slot < 0 || (s16)GetInventoryCountByIndex(GetPlayerParamsByIndex(&lbl_8025C400, 0), slot) < 10;
}

void UpdateRaiseAnimation(XActLift* action, s32 anim, const HSD_AObj* animation, s32 placement)
{
	if (anim == 7) {
		if (!AnimationEnded(animation)) {
			return;
		}
		PlayLiftAnimation(action->mOwner, CARRY_ANIM);
		XObj* target = action->mTarget;
		if (target != NULL) {
			if (target->vf128() != NULL) {
				fn_800B5044(action, LIFT_WAIT_FOR_PICKUP_SCRIPT);
			} else if ((s16)fn_800B24DC(target) == ITEM_POOL && !(target->mStatus.mFlags & ATTACHMENT_ITEM_FLAG)) {
				fn_800B5044(action, LIFT_COLLECT_ITEM);
			} else {
				fn_800B5044(action, LIFT_CARRY);
			}
			fn_800B503C(action, CARRY_FOLLOW);
		}
		return;
	}
	XObj* target = action->mTarget;
	if (target == NULL || (s16)fn_800B24DC(target) != ITEM_POOL || HasRoomForLiftItem(target)) {
		fn_800B503C(action, CARRY_START_PICKUP);
		PlayLiftAnimation(action->mOwner, 7, TRUE, 1.0f);
	} else {
		fn_800B5044(action, LIFT_WAIT_FOR_PICKUP_SCRIPT);
	}
	target = action->mTarget;
	if (target != NULL && target->vf128() != NULL && (action->mTarget->mStatus.mFlags & PICKUP_SCRIPT_FLAG)) {
		target       = action->mTarget;
		XObj* placed = fn_800B3154(&lbl_8025C400, placement);
		fn_800B504C(&lbl_8025C400, placed->vf128(), target, -1, -1);
	}
}

bool TryBrushContact(XActLift* action, const s32* jointPath)
{
	s32 path[5]     = { jointPath[0], jointPath[1], jointPath[2], jointPath[3], jointPath[4] };
	const Vec point = fn_8007E7F4(action->mTarget, 5, path);
	return fn_800CE354(action, &point, 3.0f, 1.0f, TRUE, FALSE, FALSE, NULL) != 0;
}

void ClearBrushEffect(XActLift* action)
{
	if (action->mBrushEffect != NULL) {
		LiftParticles()->Kill(action->mBrushEffectId);
		action->mBrushEffect = NULL;
	}
}

void ClearSprayEffect(XActLift* action)
{
	if (action->mSprayEffect != NULL) {
		LiftParticles()->Kill(action->mSprayEffectId);
		action->mSprayEffect = NULL;
	}
}

void UpdateCarryAnimation(XActLift* action, s32 anim, const HSD_AObj* animation, f32 frame)
{
	if (anim == 0x895) {
		if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, 0x894);
			ClearBrushEffect(action);
		} else {
			if (action->mBrushContactPending && frame > 6.0f && TryBrushContact(action, lbl_8020A5E8 + 11)) {
				action->mBrushContactPending = FALSE;
			}
			if (action->mBrushEffect == NULL) {
				action->mBrushEffectId = 0x1d;
				s32 path[5]            = { lbl_8020A5E8[16], lbl_8020A5E8[17], lbl_8020A5E8[18], lbl_8020A5E8[19], lbl_8020A5E8[20] };
				HSD_JObj* joint        = fn_800B2764(action->mTarget, 5, path);
				action->mBrushEffect   = CreateParticleByBankAndId(&lbl_8025C400, 1, action->mBrushEffectId, 0, joint, TRUE);
			}
		}
	} else if ((anim == 0x8AE || anim == 0x8AF) && AnimationEnded(animation)) {
		PlayLiftAnimation(action->mOwner, 0x894);
	}
	if (fn_800D4F0C(action)) {
		if (anim != 0x895) {
			ClearBrushEffect(action);
		}
	} else if (fn_800D4C78(action) && (anim < 0x8C2 || anim > 0x8C4)) {
		ClearSprayEffect(action);
	}
}

void PickUpPlugForConnection(XActLift* action)
{
	fn_800B1B70(action, &action->mOwner->mPlug);
	XObjPlug* plug = static_cast<XObjPlug*>(action->mTarget);
	plug->mStatus.mFlags |= CARRIED_FLAG;
	fn_800B2BD0(plug, TRUE);
	action->mCarryYawOffset = 0.0f;
	plug->SetRotationY(fn_800D4250(action->mOwner), 0);
	plug->SetRotationX(0.0f, 0);
	s32 path        = lbl_806600A0;
	HSD_JObj* joint = fn_800B2764(plug, 1, &path);
	// The existing joint constructor takes the storage for the temporary CXObj.
	union {
		u8 bytes[sizeof(CXObj)];
		void* alignment;
	} storage;
	CXObj* jointObject = fn_800D3F14(reinterpret_cast<CXObj*>(storage.bytes), joint);
	fn_80025EDC(jointObject, 0.0f, 0);
	fn_8002608C(jointObject, 0.0f, 0);
	jointObject->CXObj::~CXObj();
}

void UpdateConnectAnimation(XActLift* action, const HSD_AObj* animation, bool connectingAnim)
{
	if (!connectingAnim) {
		fn_800D3EC4(action->mOwner);
		if (IsLiftActionState(action, LIFT_CONNECT_PLUG)) {
			PlayLiftAnimation(action->mOwner, 0x9F);
			fn_800B503C(action, CARRY_CONNECT_PLUG);
		} else if (IsLiftActionState(action, LIFT_CONNECT_PLUG_FOR_POWER)) {
			PlayLiftAnimation(action->mOwner, 0xA0);
			fn_800B503C(action, CARRY_CONNECT_PLUG_ALT);
		} else {
			PlayLiftAnimation(action->mOwner, 0xBC);
			fn_800B503C(action, CARRY_CONNECT_PLUG_0400);
		}
	} else if (AnimationEnded(animation)) {
		if (IsLiftActionState(action, LIFT_CONNECT_PLUG)) {
			fn_800D4294(action->mOwner, STAND_ANIM, 0.0f);
			fn_800B5044(action, LIFT_IDLE);
			if (action->mPlugEventObject != NULL) {
				action->mPlugEventObject->vf134(0.0f);
			}
		} else if (IsLiftActionState(action, LIFT_CONNECT_PLUG_FOR_POWER)) {
			fn_800B5044(action, LIFT_WAIT_FOR_POWER);
			action->_2C = 0.2f * FRAME_RATE;
		} else {
			PlayLiftAnimation(action->mOwner, 0xBE, FALSE, 1.0f);
			fn_800B5044(action, LIFT_POWER_0400);
		}
	}
}

void ShowChargingCamera(XActLift* action)
{
	CGame& game = lbl_8025C400;
	fn_800D3EB0(&game, NAN, NAN, NAN, NAN);
	s32 path = lbl_806600AC;
	CJObj joint(fn_800B2764(&action->mOwner->mPlug, 1, &path));
	const CVec& playerPosition = action->mOwner->mMoveTranslate;
	const CVec offset          = action->mPlugEventObject->mMoveTranslate - playerPosition;
	Vec position               = playerPosition + offset * 0.3f;
	const f32 groundY          = action->mOwner->mMoveTranslate.y;
	position.y                 = 0.8f * (fn_800D3DF8(&joint).y - groundY) + groundY;
	fn_800D3DD4(&game, &position, action->mOwner->mMoveRotate.y - 45.0f * DEG2RAD, 24.0f * DEG2RAD, 100.0f, 8.0f);
	fn_800D3DB4(&game, 0);
}

void EquipLoadedItem(XActLift* action, bool alternate)
{
	if (fn_800D4FE8(action)) {
		fn_800B2518(action->mTarget, CARRIED_FLAG);
		action->mTarget = NULL;
	}
	if (action->_48 < 0 || action->mPendingItem == NULL) {
		return;
	}
	action->mPendingItem->mStatus.mFlags |= CARRIED_FLAG;
	action->mPendingItem->SetScale(0.0f, 0);
	fn_800B1B70(action, action->mPendingItem);
	if (!alternate) {
		const s16 id         = GetObjectItemId(action->mTarget);
		Params* player       = GetPlayerParamsByIndex(&lbl_8025C400, 0);
		const s16 collection = fn_800D3CB8(player, id, 1);
		const s16 index      = collection - (s16)GetStageCollectionFlagBase(STAGE_COLLECTION_ITEMS);
		if (index > 0) {
			action->mPendingItem->mPlacementParam1 = index;
		}
	}
	action->_48 = -1;
	if (!alternate && fn_800D4C78(action)) {
		fn_800D482C(action);
	}
}

inline void OffsetAhead(Vec& position, f32 yaw, f32 distance)
{
	position.x = distance * (f32)sin(yaw) + position.x;
	position.z = distance * (f32)cos(yaw) + position.z;
}

void StartSquirterAnimation(XActLift* action, u32 frames)
{
	XObjChr* owner = action->mOwner;
	const f32 yaw  = owner->mMoveRotate.y;
	Vec point      = owner->mMoveTranslate;
	OffsetAhead(point, yaw, 2.0f);
	if (fn_800CE354(action, &point, 2.0f, 1.0f, TRUE, FALSE, FALSE, NULL)) {
		action->mOwner->_158A8        = 0;
		action->mOwner->mItemTintWord = -1;
		PlayLiftAnimation(action->mOwner, 0x8D2);
		PlayLiftAnimation(action->mTarget, 17);
	} else {
		OffsetAhead(point, yaw, 2.0f);
		point.y += 7.0f;
		if (fn_800CE354(action, &point, 2.0f, 3.0f, TRUE, FALSE, FALSE, NULL)) {
			action->mOwner->_158A8        = 0;
			action->mOwner->mItemTintWord = -1;
			PlayLiftAnimation(action->mOwner, 0x8C1);
			PlayLiftAnimation(action->mTarget, 10);
		}
	}

	const s32 selected = action->mOwner->mAnimId;
	if (selected != 0x8D2 && selected != 0x8C1) {
		const s16 amount = fn_800DCE70(&action->mOwner->mParams, SQUIRTER_ITEM);
		const s32 pose   = lbl_8020A5E8[amount];
		if (pose >= 1 && pose <= 3) {
			PlayLiftAnimation(action->mOwner, 0x8C5 - pose);
			PlayLiftAnimation(action->mTarget, 14 - pose, TRUE, 1.0f);
		} else if (amount < 2) {
			action->mOwner->_158A8        = 0;
			action->mOwner->mItemTintWord = -1;
			PlayLiftAnimation(action->mOwner, 0x8C5);
			PlayLiftAnimation(action->mTarget, 14);
		}
	}
	action->mTarget->UpdateAnim(frames);
	fn_800B5044(action, LIFT_SQUIRTER_ACTIVE);
	action->mSprayContactPending = TRUE;
}

void UpdateSquirterContact(XActLift* action, s32 anim, f32 frame)
{
	if (anim < 0x8C2 || anim > 0x8C5) {
		fn_800D482C(action);
		return;
	}
	if (!action->mSprayContactPending) {
		return;
	}
	s32 sprayPath[2]     = { lbl_806600B8, lbl_806600BC };
	HSD_JObj* sprayJoint = fn_800B2764(action->mTarget, 2, sprayPath);
	s32 emptyPath[2]     = { lbl_8065D6A0, lbl_8065D6A4 };
	HSD_JObj* emptyJoint = fn_800B2764(action->mTarget, 2, emptyPath);
	const CVec point     = fn_800A2C48(fn_800B4F68(action->mTarget, sprayJoint));
	CVec travel          = point - fn_800B4F68(action->mTarget, emptyJoint);
	if (!(PSVECMag(&travel) > 0.1f)) {
		return;
	}
	const Vec scale = fn_800D3AF0(action->mTarget, sprayJoint);
	Vec contact;
	if (fn_800CE354(action, &point, scale.x, scale.y * 0.5f, FALSE, TRUE, TRUE, &contact)) {
		action->mSprayContactPending = FALSE;
		ClearSprayEffect(action);
		contact.x = scale.x * (f32)sin(action->mOwner->mMoveRotate.y) + contact.x;
		contact.z = scale.x * (f32)cos(action->mOwner->mMoveRotate.y) + contact.z;
		fn_800D3A5C(&lbl_8025C400, 1, 0x5A, 1, contact, FALSE);
	}
	if (action->mSprayContactPending && action->mSprayEffect == NULL) {
		action->mSprayEffectId  = -1;
		HSD_JObj* particleJoint = sprayJoint;
		if (anim != 0x8C5) {
			action->mSprayEffectId = 0x3C;
		} else if (frame > 10.0f) {
			action->mSprayEffectId = 0x42;
			particleJoint          = emptyJoint;
		}
		if (action->mSprayEffectId >= 0) {
			action->mSprayEffect = CreateParticleByBankAndId(&lbl_8025C400, 1, action->mSprayEffectId, 0, particleJoint, TRUE);
		}
		if (action->mSprayEffect != NULL && anim != 0x8C5) {
			psSetUserFunc(action->mSprayEffect, &lbl_80228270);
		}
	}
}

void FinishSquirterAnimation(XActLift* action, s32 anim, u32 frames)
{
	const s16 amount    = fn_800DCE70(&action->mOwner->mParams, SQUIRTER_ITEM);
	const s16 remaining = amount - 1;
	bool finished       = false;
	switch (anim) {
	case 0x8C2:
	case 0x8C3:
	case 0x8C4: {
		const s32 pose = 0x8C5 - anim;
		PlayLiftAnimation(action->mTarget, lbl_8020A5E8[remaining] == pose ? pose + 1 : pose);
		SetOrAddInventoryItemCount(&action->mOwner->mParams.mInventory, SQUIRTER_ITEM, remaining, FALSE);
		finished = true;
		break;
	}
	case 0x8C5:
		PlayLiftAnimation(action->mTarget, 1);
		finished = true;
		break;
	case 0x8D2:
		PlayLiftAnimation(action->mOwner, 0x8C0);
		PlayLiftAnimation(action->mTarget, 9);
		break;
	case 0x8C0:
		PlayLiftAnimation(action->mOwner, 0x8D3);
		PlayLiftAnimation(action->mTarget, 18);
		break;
	case 0x8D3:
	case 0x8C1:
		PlayLiftAnimation(action->mTarget, 4);
		SetOrAddInventoryItemCount(&action->mOwner->mParams.mInventory, SQUIRTER_ITEM, 11, FALSE);
		finished = true;
		break;
	default:
		break;
	}
	action->mTarget->UpdateAnim(frames);
	if (finished) {
		PlayLiftAnimation(action->mOwner, STAND_ANIM);
		fn_800B5044(action, LIFT_CARRY);
		ClearSprayEffect(action);
	}
}
} // namespace

/**
 * @note Address: 0x800D0F4C
 * @note Size: 0x2B10
 */
extern "C" void fn_800D0F4C(XActLift* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32)
{
	CGame& game             = lbl_8025C400;
	const s32 placement     = action->mTarget != NULL ? action->mTarget->mCoord._00 - GetStagePlacementByIndex(0) : -1;
	action->mPlugChargeStep = 0.0f;
	switch (action->mState) {
	case LIFT_REACH:
		if (anim != 5) {
			PlayLiftAnimation(action->mOwner, 5);
			if (action->mTarget != NULL) {
				const CVec target = fn_8008C274(action->mTarget, action->mTargetFloor, NULL);
				const f32 yaw     = fn_800B20CC(&action->mOwner->mMoveTranslate, &target);
				action->mOwner->SetRotateY(yaw, 12.0f * DEG2RAD);
			}
			if (placement < 0 && PSVECDistance(&action->mOwner->mMoveTranslate, &action->mTarget->mMoveTranslate) >= 3.0f) {
				fn_800D9A7C(&action->mOwner->mPlug, 0.2f);
			}
			return;
		}
		if (!AnimationEnded(animation)) {
			return;
		}
		PlayLiftAnimation(action->mOwner, 6, TRUE, 1.0f);
		fn_800B5044(action, LIFT_HOLD_STILL);
		if (placement < 0) {
			fn_800D9A7C(&action->mOwner->mPlug, 0.5f);
			action->_2C = 0.0f;
			PlayLiftSound(0x3A);
		} else if ((s16)fn_800B24DC(action->mTarget) == ITEM_POOL) {
			const s16 holdTime = GetItemPickupHoldTime((s16)GetObjectItemId(action->mTarget));
			action->_2C        = FRAME_RATE * (holdTime / 100.0f);
		} else {
			action->_2C = 0.5f * FRAME_RATE;
		}
		// The reach animation's final frame also counts toward the hold.
	case LIFT_HOLD_STILL:
		action->_2C -= frames;
		if (!(action->_2C <= 0.0f)) {
			break;
		}
		fn_800B5044(action, LIFT_RAISE);
	case LIFT_RAISE:
		UpdateRaiseAnimation(action, anim, animation, placement);
		break;
	case LIFT_CARRY:
		UpdateCarryAnimation(action, anim, animation, frame);
		break;
	case LIFT_WAIT_FOR_PICKUP_SCRIPT:
		if (!IsEventScriptActive(&game)) {
			if ((s16)fn_800B24DC(action->mTarget) == ITEM_POOL && !(action->mTarget->mStatus.mFlags & ATTACHMENT_ITEM_FLAG)) {
				if (HasRoomForLiftItem(action->mTarget)) {
					fn_800B5044(action, LIFT_COLLECT_ITEM);
				} else {
					fn_800B5044(action, LIFT_IDLE);
					fn_800D4294(action->mOwner, STAND_ANIM, 0.0f);
					action->mTarget = NULL;
				}
			} else {
				fn_800B5044(action, LIFT_CARRY);
			}
		}
		break;
	case LIFT_PUT_DOWN:
		if (anim != 9) {
			PlayLiftAnimation(action->mOwner, 9);
			fn_800B503C(action, CARRY_PUT_DOWN);
		} else if (AnimationEnded(animation)) {
			fn_800D4294(action->mOwner, STAND_ANIM, 0.0f);
			fn_800B5044(action, LIFT_IDLE);
		}
		break;
	case LIFT_CONNECT_PLUG:
	case LIFT_CONNECT_PLUG_FOR_POWER:
	case LIFT_CONNECT_PLUG_0400:
	case LIFT_CONNECT_ANIMATION: {
		const bool connecting = anim == 0x9f || anim == 0xa0 || anim == 0xbc;
		if (action->mState != LIFT_CONNECT_ANIMATION && !connecting) {
			PickUpPlugForConnection(action);
		}
		UpdateConnectAnimation(action, animation, connecting);
		break;
	}
	case LIFT_UNPLUG:
		if (anim != 0xAD) {
			PlayLiftAnimation(action->mOwner, 0xAD, FALSE, 1.0f);
			action->mOwner->UpdateAnim(0);
			fn_800B1B70(action, &action->mOwner->mPlug);
			fn_800B503C(action, CARRY_DISCONNECT_PLUG);
			action->mCarryYawOffset = 0.0f;
		} else if (AnimationEnded(animation)) {
			s32 bodyPath             = lbl_806600A4;
			const CVec jointPosition = fn_8007E7C8(action->mOwner, 1, &bodyPath);
			action->mOwner->SetPos(jointPosition, 0);
			fn_800C9C34(action->mOwner);
			s32 resetPath = lbl_806600A8;
			fn_8009F4F8(action->mOwner, 1, &resetPath, 0.0f, 0.0f, 0.0f);
			PlayLiftAnimation(action->mOwner, CARRY_ANIM, FALSE, 1.0f);
			fn_800B5044(action, LIFT_CARRY);
			action->mPlugEventObject = NULL;
		}
		break;
	case LIFT_WAIT_FOR_POWER:
		action->_2C -= frames;
		if (action->_2C <= 0.0f) {
			action->_2C = 0.0f;
			if (action->mPlugEventObject == NULL || action->mPlugEventObject->vf134(0.0f)) {
				PlayLiftAnimation(action->mOwner, 0xAB);
				fn_800B5044(action, LIFT_USE_POWER);
				if (action->mPlugEventObject != NULL && (s16)GetObjectItemId(action->mPlugEventObject) == 0) {
					ShowChargingCamera(action);
				}
			} else {
				fn_800B5044(action, LIFT_STOP_POWER);
			}
		}
		break;
	case LIFT_USE_POWER: {
		const Params& stats  = action->mOwner->mParams;
		const s32 chargeAnim = (stats.mBattery > 0.0f && stats.mBattery / stats.mMaxBattery > 0.2f) ? 0xAB : 0xAE;
		if (anim != chargeAnim) {
			PlayLiftAnimation(action->mOwner, chargeAnim);
		}
		if (action->mPlugEventObject != NULL) {
			const f32 chargePerSecond = (s32)GetPlayerActionParameter(9) / 100.0f;
			action->mPlugChargeStep   = frames * (chargePerSecond / FRAME_RATE);
			if (!action->mPlugEventObject->vf134(action->mPlugChargeStep)) {
				action->mPlugChargeStep = 0.0f;
				fn_800B5044(action, LIFT_STOP_POWER);
			}
		}
		break;
	}
	case LIFT_STOP_POWER:
		if (anim != 0xAC) {
			PlayLiftAnimation(action->mOwner, 0xAC);
			action->mOwner->UpdateAnim(0);
			fn_800B503C(action, CARRY_DISCONNECT_PLUG_ALT);
			game._43D0 = 0;
			if (action->mPlugEventObject != NULL && GetObjData(&action->mPlugEventObject->mCoord)->_14 == 9) {
				static_cast<XObjFlags*>(action->mPlugEventObject)->GetFlagIndex();
			}
		} else if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, CARRY_ANIM);
			fn_800B5044(action, LIFT_CARRY);
			action->mPlugEventObject = NULL;
		}
		break;
	case LIFT_POWER_0400_ANIMATION:
		if (anim != 0xBF) {
			PlayLiftAnimation(action->mOwner, 0xBF, FALSE, 1.0f);
			if (action->mPlugEventObject != NULL) {
				PlayLiftAnimation(action->mPlugEventObject, 1, FALSE, 1.0f);
			}
		} else if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, CARRY_ANIM);
			fn_800B5044(action, LIFT_CARRY);
			fn_800B503C(action, CARRY_FOLLOW);
			action->mPlugEventObject = NULL;
			fn_800B2BD0(static_cast<XObjPlug*>(action->mTarget), TRUE);
		} else {
			XObjPlug* plug = static_cast<XObjPlug*>(action->mTarget);
			if (frame > 142.0f) {
				plug->_D3C = 0;
			} else if (frame > 85.0f) {
				if (plug->_D3C != 0xffffffff) {
					const f32 battery = action->mOwner->mParams.mBattery - 10.0f;
					fn_800D3D70(&action->mOwner->mParams, battery < 0.0f ? 0.0f : battery);
				}
				plug->_D3C = -1;
			}
		}
		break;
	case LIFT_UNPLUG_0400:
	case LIFT_STOP_POWER_0400: {
		const s32 unplugAnim = action->mState == LIFT_UNPLUG_0400 ? 0xBD : 0xAC;
		if (anim != unplugAnim) {
			PlayLiftAnimation(action->mOwner, unplugAnim, FALSE, 1.0f);
			action->mOwner->UpdateAnim(0);
			fn_800B503C(action, CARRY_DISCONNECT_PLUG_0400);
		} else if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, CARRY_ANIM);
			fn_800B5044(action, LIFT_CARRY);
			action->mPlugEventObject = NULL;
		}
		break;
	}
	case LIFT_COLLECT_ITEM:
		if (anim != 10) {
			PlayLiftAnimation(action->mOwner, 10);
			fn_800B503C(action, CARRY_FINISH_PICKUP_ALT);
			ClearBrushEffect(action);
			if (action->mSprayEffect != NULL) {
				LiftParticles()->Kill(action->mSprayEffectId);
				// Retail clears the brush effect again on this path.
				action->mBrushEffect = NULL;
			}
		} else if (AnimationEnded(animation)) {
			fn_800B5044(action, LIFT_IDLE);
			fn_800B503C(action, CARRY_COLLECT_ITEM);
			fn_800D4294(action->mOwner, STAND_ANIM, 0.0f);
			if (action->mTarget != NULL && (s16)fn_800B24DC(action->mTarget) == ITEM_POOL) {
				const s16 id   = GetObjectItemId(action->mTarget);
				const s8 sound = GetItemSoundIndex(id, 1);
				if (sound >= 0) {
					PlayLiftSound(GetItemReleaseSoundId(sound));
				}
			}
		}
		break;
	case LIFT_LOAD_ATTACHMENT:
		action->mPendingItem = action->_48 < 0 ? NULL : fn_800D3D0C(&game, action->_48);
		fn_800B5044(action, LIFT_WAIT_FOR_ATTACHMENT);
	case LIFT_WAIT_FOR_ATTACHMENT:
		if (action->mPendingItem != NULL) {
			if (!fn_800D3CDC(action->mPendingItem)) {
				return;
			}
			game.mStatus.mFlags |= 0x1000ULL;
		}
		fn_800B5044(action, LIFT_EQUIP_ATTACHMENT);
	case LIFT_EQUIP_ATTACHMENT:
		if (anim != 11) {
			PlayLiftAnimation(action->mOwner, 11, TRUE, 1.0f);
			fn_800B503C(action, CARRY_FINISH_PICKUP);
			EquipLoadedItem(action, false);
		} else if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, CARRY_ANIM);
			fn_800B5044(action, LIFT_CARRY);
			fn_800B503C(action, CARRY_FOLLOW);
		}
		break;
	case LIFT_PUT_AWAY_ATTACHMENT:
		if (anim != 0xDD) {
			PlayLiftAnimation(action->mOwner, 0xDD);
			fn_800B503C(action, CARRY_USE_HAND_MATRIX);
		} else if (AnimationEnded(animation)) {
			fn_800D4294(action->mOwner, STAND_ANIM, 0.0f);
			fn_800B5044(action, LIFT_IDLE);
			fn_800B503C(action, CARRY_RELEASE_ITEM);
		}
		break;
	case LIFT_LOAD_ATTACHMENT_ALT:
		action->mPendingItem = action->_48 < 0 ? NULL : fn_800D3D0C(&game, action->_48);
		fn_800B5044(action, LIFT_WAIT_FOR_ATTACHMENT_ALT);
	case LIFT_WAIT_FOR_ATTACHMENT_ALT:
		if (action->mPendingItem != NULL) {
			if (!fn_800D3CDC(action->mPendingItem)) {
				return;
			}
			game.mStatus.mFlags |= 0x1000ULL;
		}
		fn_800B5044(action, LIFT_EQUIP_ATTACHMENT_ALT);
	case LIFT_EQUIP_ATTACHMENT_ALT:
		if (anim != 0xEC) {
			PlayLiftAnimation(action->mOwner, 0xEC, TRUE, 1.0f);
			fn_800B503C(action, CARRY_USE_HAND_MATRIX_ALT);
			EquipLoadedItem(action, true);
		} else if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, CARRY_ANIM);
			fn_800B5044(action, LIFT_CARRY);
			fn_800B503C(action, CARRY_CLEAR_HAND_MATRIX);
		}
		break;
	case LIFT_BRUSH_START:
		PlayLiftAnimation(action->mOwner, 0x895, TRUE);
		PlayLiftAnimation(action->mTarget, 1, TRUE);
		fn_800B5044(action, LIFT_BRUSH_FIRST_CONTACT);
		action->mBrushContactPending = TRUE;
		break;
	case LIFT_BRUSH_FIRST_CONTACT:
		if (frame > 2.0f) {
			fn_800B5044(action, LIFT_CARRY);
			if (TryBrushContact(action, lbl_8020A5E8 + 21)) {
				action->mBrushContactPending = FALSE;
			}
		}
		break;
	case LIFT_SPOON_START:
		PlayLiftAnimation(action->mOwner, 0x8B7, TRUE);
		PlayLiftAnimation(action->mTarget, 5, TRUE);
		fn_800B5044(action, LIFT_SPOON_STRIKE);
		break;
	case LIFT_SPOON_STRIKE:
		if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, 0x8AE, TRUE);
			fn_800B5044(action, LIFT_CARRY);
			const f32 yaw = action->mOwner->mMoveRotate.y;
			Vec point     = action->mOwner->mMoveTranslate;
			OffsetAhead(point, yaw, 3.0f);
			if (!fn_800CE354(action, &point, 1.0f, 1.0f, TRUE, FALSE, FALSE, NULL)) {
				PlayLiftAnimation(action->mOwner, 0x8AF, TRUE);
				PlayLiftSound(0x110);
				s32 path[2]     = { lbl_806600B0, lbl_806600B4 };
				const CVec end  = fn_8007E7F4(action->mTarget, 2, path);
				const Vec scale = fn_800D3C00(action->mTarget);
				fn_800D3BA4(&game, 1, 0x2E, 1, end, scale, FALSE);
			}
		}
		break;
	case LIFT_MUG_USE:
		if (anim != 0x8B1) {
			PlayLiftAnimation(action->mOwner, 0x8B1);
			PlayLiftAnimation(action->mTarget, 4);
			action->mMugEffect = NULL;
		} else if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, 0x8B2);
			PlayLiftAnimation(action->mTarget, 1);
			fn_800B5044(action, LIFT_MUG_WAIT);
		} else if (fn_800A2D88(action->mOwner) > 10.0f && action->mMugEffect == NULL) {
			action->mMugEffectId = 0x2F;
			action->mMugEffect   = CreateParticleByBankAndId(&game, 1, action->mMugEffectId, 1, action->mOwner->mJObj, FALSE);
		}
		break;
	case LIFT_MUG_FINISH:
		if (anim != 0x8B3) {
			PlayLiftAnimation(action->mOwner, 0x8B3);
			PlayLiftAnimation(action->mTarget, 1);
		} else if (AnimationEnded(animation)) {
			PlayLiftAnimation(action->mOwner, CARRY_ANIM);
			fn_800B5044(action, LIFT_CARRY);
		}
		break;
	case LIFT_COLLECT_ATTACHMENT:
		fn_800D4998(action);
		break;
	case LIFT_SQUIRTER_START:
		StartSquirterAnimation(action, frames);
		break;
	case LIFT_SQUIRTER_ACTIVE:
		if (AnimationEnded(animation)) {
			FinishSquirterAnimation(action, anim, frames);
		} else {
			UpdateSquirterContact(action, anim, frame);
		}
		break;
	default:
		break;
	}
}
