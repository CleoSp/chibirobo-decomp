// chibi robo's actions, the GameCube's objb_act.cpp: .text 0x800F48E0-0x8010E548. The
// functions come in the reverse of the GameCube's order, GetTargetFloorPosition first; the tumble
// action follows UpdatePushedObject, then the copter, popper and radar actions.
// The empty fn_8010E548 that still opens xobjattachment.cpp is most likely the GameCube's
// DrawPlayerRadarEffects, the GameCube file's first function and so this file's last.
// NONMATCHING: all action updates have source now; the remaining differences are in inline boundaries,
// aggregate temporaries and scheduling. The GameCube's src/game/objb_act.cpp was a template, not a copy.
// GetStagePlacementScale, GetTargetFloorPosition, GetLiftTargetContactOffset and UpdatePushedObject differ in
// scheduling and stack slots. UpdatePlayerRopeAction has the retail calls, but its sin/cos and vector temporaries differ.
#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h" // the Wii MSL's out-of-line __fpclassifyf
#include "nw4r/ef/ef_resource.h"
#include "nw4r/ef/ef_res_emitter.h"
#include "game/wii/xobjflags.h" // first: its AnimSfx needs the real nw4r::math, ahead of xobj.h's shim
#include "game/wii/xobj.h"
#include "game/wii/xobjattachment.h"
#include "game/wii/xobjleticker.h"
#include "game/wii/cgame.h"
#include "game/wii/csound.h"
#include "game/wii/xact.h"
#include "game/wii/cpadact.h"
#include "game/wii/menuutil.h"
#include "game/wii/cvec.h"
#include "game/wii/inventory.h"
#include "game/gmath.h"
#include <math.h>
#include <stdlib.h>
#include "nw4r/math/math_arithmetic.h"
#include "game/wii/globals.h"
#include "game/wii/xobjchr.h"
#include "game/wii/fbtexeff.h"
#include "game/wii/ceffect.h"
#include "game/wii/evt.h"
#include "game/wii/stagedata.h"
#include "game/wii/cgs.h"
#include <cmath>

extern "C" {
void PutAwayLiftedObject(XActLift* act);
void SetPlugCordSpeed(XObjPlug* plug, f32 speed);
BOOL IsLiftTargetPlug(XActLift* act);
extern s32 gRefreshRate;
Vec GetLiftTargetContactOffset(const XActLift* act, XObj* target);
Vec GetTargetFloorPosition(XAction* act);
BOOL IsCarryingToothbrush(XActLift* act);
BOOL IsCarryingSpoon(XActLift* act);
BOOL IsCarryingMug(XActLift* act);
BOOL IsCarryingSquirter(XActLift* act);
BOOL CheckCarriedObjectContacts(XActLift* act, const Vec* pos, f32 radius, f32 height, BOOL checkItem, BOOL checkEvent, BOOL checkOthers,
                                Vec* result);
}

// holding the item and not throwing it
static bool IsCarryingTool(const XAction& action, s16 item)
{
	const XObj* target = action.mTarget;
	return target != NULL && (target->mStatus.mFlags & 0x400000000000ULL) && target->GetPool() == 8 && target->GetObjFlags() == item
	    && action.mTargetState != 15;
}

static const s32 sSquirterChargeLevels[11] = { 0, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3 };

static inline Vec GetPlacementScale(const StagePlacement* placement)
{
	Vec value;
	value.x = placement->mScale[0] / 100.0f;
	value.y = placement->mScale[1] / 100.0f;
	value.z = placement->mScale[2] / 100.0f;
	return value;
}

// the GameCube objectfloorquery.h inline: the Wii keeps the reference signature and
// forwards to the pointer-taking virtual, so the CVec arguments materialize as
// temporaries on the caller's stack
static inline u32 ProbeObjectFloor(XObj* obj, const CVec& from, const CVec& to, f32 radius, f32 height, Vec* push, Vec* contact, s32* floor)
{
	return obj->TestFloorCollision(&from, &to, radius, height, push, contact, floor, 0);
}

static const f32 pushAngleTolerance = 0.1f * DEG2RAD;

static inline Vec PushEdgePoint(const XObj* obj, s32 index, bool first, f32 height)
{
	const Vec& point = first ? obj->mEdges[index].mFrom : obj->mEdges[index].mTo;
	Vec v            = { obj->mMoveTranslate.x + point.x, height, obj->mMoveTranslate.z + point.z };
	return v;
}

// the heading straight into the edge of the floor he pushes
static inline f32 FacingPushEdge(XAction* act)
{
	s32 index   = act->mTarget->mSelectedFloorIndex;
	Vec& player = *act->mOwner->GetPos();
	Vec a       = PushEdgePoint(act->mTarget, index, true, player.y);
	Vec b       = PushEdgePoint(act->mTarget, index, false, player.y);
	CVec normal;
	GetOutwardPerpendicularToEdge(&player, &a, &b, &normal);
	return WrapAngle(atan2(normal.x, normal.z));
}

static inline void RopeAnim(XActRope* act, s32 id, f32 loop, BOOL force = FALSE, f32 start = 0.0f)
{
	act->mOwner->SetAnim(id, force, start, 1.0f, loop, 15.0f);
}

static inline void ReleaseRopePlug(XActRope* act, f32 frame, f32 threshold)
{
	if (CheckStageFlag(gGame.mStage, 1)) {
		XObjPlug* plug = &act->mOwner->mPlug;
		if (plug->mConnection && frame >= threshold) {
			plug->mConnection = 0;
			PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
		}
	}
}

static inline void SyncRopePosition(XObjChr* owner)
{
	if (owner->mMoveTranslate.y != owner->mLastPos.y)
		owner->mStatus.mFlags |= 0x0010000000000000ULL;
	owner->mLastPos = owner->mMoveTranslate;
}

static inline void StandAfterLift(XObjChr* owner, f32 blend = 0.0f)
{
	owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, blend, 15.0f);
	owner->mIdleLoops = 3;
}

static inline void PositionPlayerAroundRopeTarget(XActRope* act, f32 angle)
{
	if (act->mTarget != NULL) {
		const CVec dir(act->mTargetOffset.x, 0.0f, act->mTargetOffset.z);
		f32 dist = dir.Length();
		act->mOwner->SetTranslateX(act->mTarget->GetPos()->x - dist * (f32)sin(angle));
		act->mOwner->SetTranslateZ(act->mTarget->GetPos()->z - dist * (f32)cos(angle));
	}
}

static inline void ApplyPlayerJumpStrength(XActJump* act, f32 strength)
{
	if (gGame.mEvt.mData.mScript != NULL) {
		act->mTargetStrength = 0.0f;
		act->mStrength       = 0.0f;
	} else {
		act->mTargetStrength = strength;
		act->mStrength       = strength;
		if (act->mTargetStrength >= 50.0f) {
			XObjChr* chr = act->mOwner;
			if (chr->mLift.mState != 0 && IsCarryingTool(chr->mLift, 22)) {
				PutAwayLiftedObject(&chr->mLift);
				if (act->mTargetStrength >= 60.0f) {
					act->mState                 = 0;
					act->mOwner->mTumble.mState = 1;
					act->mOwner->SetAnim(0x35, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				}
			}
		}
	}
}

extern "C" {

/**
 * @note Address: 0x800F48E0
 * @note Size: 0x304
 */
// where the held floor of the target is
Vec GetTargetFloorPosition(XAction* act)
{
	if (act->mTarget != NULL) {
		CVec position = *act->mTarget->GetPos();
		CVec offset   = *act->mTarget->GetScale() * GetFloorCenterOffset(&act->mTarget->mFloors, act->mTargetFloor);
		CVec extent   = *act->mTarget->GetScale() * GetFloorExtent(&act->mTarget->mFloors, act->mTargetFloor);
		f32 yaw       = act->mTarget->mMoveRotate.y + GetFloorYawRadians(&act->mTarget->mFloors, act->mTargetFloor);
		Mtx translate, local, rotate, scale, result;
		PSMTXTrans(translate, position.x, position.y, position.z);
		PSMTXTrans(local, offset.x, offset.y, offset.z);
		PSMTXScale(scale, extent.x, extent.y, extent.z);
		PSMTXRotRad(rotate, 'y', yaw);
		PSMTXConcat(translate, rotate, result);
		PSMTXConcat(result, local, result);
		PSMTXConcat(result, scale, result);
		Vec point = Vec();
		PSMTXMultVec(result, &point, &point);
		return point;
	}
	return Vec();
}

static inline void ResetLiftState(XActLift* act)
{
	if (act->mTarget != NULL) {
		act->mTarget->mStatus.mFlags &= ~0x10000ULL;
		act->mTarget->mStatus.mFlags &= ~0x0400000000000000ULL;
	}
	act->Reset();
	act->mContactEffect = NULL;
	act->mUseEffect     = NULL;
	act->mToolEffect    = NULL;
	act->_58            = 0;
	act->_80 = act->_84 = act->_88 = 0.0f;
	act->_AC                       = 0;
}

/**
 * @note Address: 0x800F4BE4
 * @note Size: 0xD4
 */
void InitializePlayerLiftAction(XActLift* act, XObjChr* owner)
{
	act->Init(owner);
	act->mPendingItemId = -1;
	act->mTimer         = 0.0f;
	ResetLiftState(act);
}

/**
 * @note Address: 0x800F4CB8
 * @note Size: 0xB8
 */
void ResetPlayerLiftAction(XActLift* act)
{
	ResetLiftState(act);
}

/**
 * @note Address: 0x800F4D70
 * @note Size: 0x44
 */
BOOL IsLiftTargetPlug(XActLift* act)
{
	return act->mTarget != NULL && act->mTarget->GetPool() == 0x18;
}

/**
 * @note Address: 0x800F4DB4
 * @note Size: 0xBC
 */
BOOL IsCarryingToothbrush(XActLift* act)
{
	return IsCarryingTool(*act, 0x10);
}

/**
 * @note Address: 0x800F4E70
 * @note Size: 0xBC
 */
BOOL IsCarryingSpoon(XActLift* act)
{
	return IsCarryingTool(*act, 0x15);
}

/**
 * @note Address: 0x800F4F2C
 * @note Size: 0xBC
 */
BOOL IsCarryingMug(XActLift* act)
{
	return IsCarryingTool(*act, 0x16);
}

/**
 * @note Address: 0x800F4FE8
 * @note Size: 0xBC
 */
BOOL IsCarryingSquirter(XActLift* act)
{
	return IsCarryingTool(*act, 0x38);
}

/**
 * @note Address: 0x800F50A4
 * @note Size: 0x108
 */
// NONMATCHING: retail tests states 34/35 and 36 as nested boolean flags rather than a range check
BOOL IsUsingMug(XActLift* act)
{
	return IsCarryingTool(*act, 0x16) && (act->mState >= 34 && act->mState <= 36);
}

/**
 * @note Address: 0x800F51AC
 * @note Size: 0x1BC
 */
// drops the item he's carrying, it goes in his inventory
void PutAwayLiftedObject(XActLift* act)
{
	s32 anim = act->mOwner->GetAnimId();
	if (anim == 0x8B1 || anim == 0x8B3) {
		act->mOwner->SetAnim(0x8B2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	} else if (anim == 11) {
		act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	}
	act->mState              = 0;
	act->mOwner->mAttachment = 0;
	act->mTarget->mStatus.mFlags &= ~0x0200000000000000ULL;
	act->mTarget->SetAnim(7, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
	act->mTargetState = 20;
	XObjItem* item    = static_cast<XObjItem*>(act->mTarget);
	SetOrAddInventoryItemCount(&act->mOwner->mParams.mInventory, item->GetItem(), 1, TRUE);
	item->SetFlag();
	PlayWiiSoundEffect(&gGame.mSound, 0xA6, 1.0f, 0.0f);
}

/**
 * @note Address: 0x800F5368
 * @note Size: 0x5C
 */
// the held item takes his item tint
void ApplyPlayerItemTintToTarget(XAction* act)
{
	act->mTarget->SetDiffuseColor(act->mOwner->mItemTint);
}

/**
 * @note Address: 0x800F53C4
 * @note Size: 0x824
 */
// NONMATCHING: retail compares the state with 13 and 14 (and 34 and 35) one at a time, this build folds each
// pair into one range compare; register allocation differs as well
void XActLift::HandleInput(const CPadOne& pad, f32& moveWeight)
{
	if (mState == 4) {
		XObjChr* chr = mOwner;
		if (chr->mJump.mState != 0) {
			return;
		}
		if (chr->mHang.mState != 0) {
			return;
		}
		if (chr->mTumble.mState != 0) {
			return;
		}
		if (chr->mSuits.mChangeStep != 0) {
			return;
		}
		if (chr->mMenu.IsOpen()) {
			return;
		}
		if (!gGame.IsRunning()) {
			return;
		}
		if (gGame.GetStatusFlags(0x100)) {
			return;
		}
		if (gGame.mEvt.mData.mScript != NULL) {
			return;
		}
		if (mOwner->GetAnimId() == 0x895 || mOwner->GetAnimId() == 0x152 || mOwner->GetAnimId() == 0x153 || mOwner->GetAnimId() == 0x154
		    || mOwner->GetAnimId() == 0x8AE || mOwner->GetAnimId() == 0x8AF || mOwner->GetAnimId() == 0x155 || mOwner->GetAnimId() == 0x156
		    || mOwner->GetAnimId() == 0x157) {
			moveWeight = 0.0f;
			return;
		}
		// a sets it down (6), b puts an item away (20) and sets anything else down
		if (gWiiPointer.Check(1)) {
			if (mTarget == NULL) {
				return;
			}
			if (mTarget->GetPool() == 8) {
				return;
			}
			if (mOwner->mPreviousContactObject >= 0 && (gGame.mXObjs.mObjects[mOwner->mPreviousContactObject]->mStatus.mFlags & 0x20)) {
				moveWeight = 0.0f;
				return;
			}
			if (mTarget->GetPool() == 0x18) {
				return;
			}
			mState     = 6;
			moveWeight = 0.0f;
		} else if (gWiiPointer.Check(2)) {
			if (mTarget != NULL) {
				if (mTarget->GetPool() == 8) {
					if (mOwner->GetAttachment() == 0) {
						mState = 20;
					}
				} else if (mTarget->GetPool() != 0x18 || !mOwner->mMenu.IsOpen()) {
					mState = 6;
				}
			}
			moveWeight = 0.0f;
		}
	} else if (mState == 13 || mState == 14) {
		// a or b stops giving power and pulls the plug (15)
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL && (gWiiPointer.Check(1) || gWiiPointer.Check(2))) {
			mState = 15;
			mTimer = 0.0f;
		}
		moveWeight = 0.0f;
	} else if (mState == 16) {
		if (gGame.IsRunning()) {
			if (_84 == HALF_PI) {
				mState = 17;
				if (mPlugTarget != NULL) {
					InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 0);
				}
				// a plug that is connected costs ten watts
				if (((XObjPlug*)mTarget)->mConnection != -1) {
					f32 battery = mOwner->mParams.mBattery - 10.0f;
					if (battery < 0.0f) {
						battery = 0.0f;
					}
					mOwner->mParams.SetBattery(battery);
				}
				mTimer = 0.0f;
			} else if (gWiiPointer.Check(2)) {
				mState = 18;
				if (mPlugTarget != NULL) {
					InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 0);
				}
				mTimer = 0.0f;
			}
		}
		moveWeight = 0.0f;
	} else if (mState == 29) {
		// the first frames of a toothbrush stroke leave the stick alone
	} else if (mState == 31) {
	} else if (mState == 33) {
		moveWeight = 0.0f;
	} else if (mState == 34 || mState == 35) {
		// he uses the mug for as long as a is held
		if (!(pad.mButton & ((1ULL << RemoteA) | (1ULL << GameCubeA))) || gGame.mEvt.mData.mScript != NULL
		    || IsPlayerBlockingEvents(mOwner)) {
			mState = 36;
		}
		moveWeight = 0.0f;
	} else if (mState != 0) {
		moveWeight = 0.0f;
	}
}

static inline EffectInstance* StartLiftEffect(u32 id, MtxP mtx)
{
	EffectInstance* effect = fn_800A11A4((EffectInstance*)&gGame.mEvtPtcl, id, 1);
	if (effect != NULL) {
		effect->mtx = mtx;
		UpdateEffectMtx(effect);
	}
	return effect;
}

/**
 * @note Address: 0x800F5BE8
 * @note Size: 0x42D8
 */
// NONMATCHING: the calls and their SetAnim arguments follow retail's order. State 33's 0x156 release block is laid out
// before the swing test rather than after it, and vector temporaries, stack homes and register scheduling still differ.
void UpdateLiftActionAnimation(XActLift* act, s32 anim, CObj* model, u32 frames, f32 frame, f32 end)
{
	s32 placement     = act->mTarget != NULL ? (s32)(act->mTarget->mCoord.mPlacement - GetStagePlacementByIndex(0)) : -1;
	act->mBatteryCost = 0.0f;
	switch (act->mState) {
	case 1: {
		s32 liftAnim
		    = (placement >= 0 && act->mTarget->GetCategory() == 8 && GetItemFlagsMasked(act->mTarget->GetItem(), 0x8000) != 0) ? 0x158 : 5;
		if (anim != liftAnim) {
			act->mOwner->SetAnim(liftAnim, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			if (act->mTarget != NULL) {
				Vec point           = GetFloorContactPosition(act->mTarget, act->mTargetFloor, NULL);
				const Vec* ownerPos = act->mOwner->GetPos();
				act->mOwner->SetRotateY(atan2(point.x - ownerPos->x, point.z - ownerPos->z), 12.0f * DEG2RAD);
			}
			if (placement < 0 && PSVECDistance(act->mOwner->GetPos(), act->mTarget->GetPos()) >= 3.0f) {
				SetPlugCordSpeed(&act->mOwner->mPlug, 0.2f);
			}
			act->_AC
			    = act->mTarget != NULL && act->mTarget->GetEventScript() != NULL && (act->mTarget->mStatus.mFlags & 0x10000000000ULL) != 0;
			break;
		}
		if (!model->IsAnimDone()) {
			break;
		}
		if (placement >= 0 && act->mTarget->GetCategory() == 8 && GetItemFlagsMasked(act->mTarget->GetItem(), 0x8000) != 0) {
			act->mOwner->SetAnim(0x159, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 1, 1, 2);
		} else {
			act->mOwner->SetAnim(6, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
		}
		act->mState = 2;
		if (placement < 0) {
			SetPlugCordSpeed(&act->mOwner->mPlug, 0.5f);
			act->mTimer = 0.0f;
			PlayWiiSoundEffect(&gGame.mSound, 0xA7, 1.0f, 0.0f);
		} else if (act->mTarget->GetCategory() == 8) {
			act->mTimer = gRefreshRate * (GetItemPickupHoldTime(act->mTarget->GetItem()) / 100.0f);
		} else {
			act->mTimer = 0.5f * gRefreshRate;
		}
	}
	case 2:
		if (placement >= 0 && act->mTarget->GetCategory() == 8 && GetItemFlagsMasked(act->mTarget->GetItem(), 0x8000) != 0) {
			if ((gWiiPointer.mTrigger & 0x0C01000000000000ULL)
			    || (nw4r::math::FAbs(gWiiPointer.mRemoteAcceleration[0].y - gWiiPointer.mRemoteAcceleration[1].y) > 0.6f
			        && gWiiPointer.mRemoteAcceleration[0].y < 0.0f && gWiiPointer.mRemoteAcceleration[1].y < 0.0f
			        && gWiiPointer.mRemoteAcceleration[2].y < 0.0f && gWiiPointer.mRemoteAcceleration[3].y < 0.0f
			        && gWiiPointer.mRemoteAcceleration[4].y < 0.0f)) {
				if (gGame.mEvt.mData.mScript == NULL) {
					act->mState = 3;
					InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 2);
				}
			} else {
				if ((gWiiPointer.mTrigger & 0x0002000000000020ULL) || gGame.mEvt.mData.mScript != NULL
				    || IsPlayerBlockingEvents(act->mOwner)) {
					act->mState = 0;
					StandAfterLift(act->mOwner);
					act->mTarget = NULL;
					act->_AC     = 0;
					InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 2);
				}
				break;
			}
		} else {
			if ((act->mTimer -= frames) > 0.0f) {
				break;
			}
			act->mState = 3;
		}
	case 3:
		if (anim != 7) {
			BOOL room = TRUE;
			if (act->mTarget != NULL && act->mTarget->GetCategory() == 8) {
				s32 slot = FindOwnedInventoryItemIndex(gGame.GetPlayer()->mParams.mInventory.mItems, act->mTarget->GetItem());
				if (slot >= 0 && gGame.GetPlayer()->mParams.mInventory.mItems[slot].mCount >= 10) {
					room = FALSE;
				}
			}
			if (room) {
				act->mTargetState = 1;
				act->mOwner->SetAnim(7, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			} else {
				act->mState = 5;
			}
			if (act->mTarget != NULL && act->mTarget->GetEventScript() != NULL && (act->mTarget->mStatus.mFlags & 0x10000000000ULL)) {
				XObj* target       = act->mTarget;
				const void* script = gGame.mXObjs.mObjects[placement]->GetEventScript();
				if (!IsPlayerBlockingEvents(gGame.GetPlayer())) {
					StartOrQueueEventScript(&gGame.mEvt, (u8*)script, target, -1, -1);
				}
			}
			if (act->mTarget != NULL && (act->mTarget->mStatus.mFlags & 0x800000)) {
				act->mTarget->mStatus.mFlags &= ~0x800000ULL;
				u32 materialFlags[5];
				materialFlags[0] = act->mTarget->mStatus.mFlags & 0x800000;
				materialFlags[1] = act->mTarget->mStatus.mFlags & 0x200000;
				materialFlags[2] = act->mTarget->mStatus.mFlags & 0x40;
				materialFlags[3] = act->mTarget->mStatus.mFlags & 0x20000;
				materialFlags[4] = act->mTarget->mStatus.mFlags & 0x400000;
				act->mTarget->ApplyMaterialPresets(materialFlags);
				act->mTarget->mScreenBoundsValid = 0;
			}
			act->_AC = 0;
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			s32 last = act->mOwner->GetAnimEndFrame();
			if (last >= frames) {
				fn_800E3AE4(act->mOwner, last - frames);
			}
			if (act->mTarget != NULL) {
				if (act->mTarget->GetEventScript() != NULL) {
					act->mState = 5;
				} else if (act->mTarget->GetCategory() == 8 && !(act->mTarget->mStatus.mFlags & 0x400000000000ULL)) {
					act->mState = 20;
				} else {
					act->mState = 4;
				}
				act->mTargetState = 4;
			}
		}
		break;
	case 4:
		if (anim == 0x895) {
			if (model->IsAnimDone()) {
				act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				if (act->mContactEffect) {
					fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mContactEffectId, FALSE);
					act->mContactEffect = NULL;
				}
			} else {
				if (act->mCheckContact && frame > 6.0f) {
					Vec position = act->mTarget->GetJointPos("null");
					if (CheckCarriedObjectContacts(act, &position, 3.0f, 1.0f, TRUE, FALSE, FALSE, NULL)) {
						act->mCheckContact = FALSE;
					}
				}
				if (!act->mContactEffect) {
					act->mContactEffectId = 0x1D;
					act->mContactEffect   = StartLiftEffect(act->mContactEffectId, act->mTarget->GetWorldMtx("null"));
				}
			}
		} else if ((anim == 0x8AE || anim == 0x8AF) && model->IsAnimDone()) {
			act->mOwner->SetAnim(0x894, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mTarget->SetAnim(1, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
		}
		if (IsCarryingToothbrush(act)) {
			if (anim != 0x895 && act->mContactEffect) {
				fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mContactEffectId, FALSE);
				act->mContactEffect = NULL;
			}
		} else if (IsCarryingSquirter(act) && anim != 0x8C2 && anim != 0x8C3 && anim != 0x8C4 && act->mToolEffect) {
			fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mToolEffectId, FALSE);
			act->mToolEffect = NULL;
		}
		break;
	case 5:
		if (gGame.mEvt.mData.mScript == NULL) {
			if (act->mTarget->GetCategory() == 8 && !(act->mTarget->mStatus.mFlags & 0x400000000000ULL)) {
				BOOL room = TRUE;
				s32 slot  = FindOwnedInventoryItemIndex(gGame.GetPlayer()->mParams.mInventory.mItems, act->mTarget->GetItem());
				if (slot >= 0 && gGame.GetPlayer()->mParams.mInventory.mItems[slot].mCount >= 10) {
					room = FALSE;
				}
				if (room) {
					act->mState = 20;
				} else {
					act->mState = 0;
					StandAfterLift(act->mOwner);
					if (act->mTarget->mCoord.mPlacement->mFlags & 0x80) {
						act->mTarget->mStatus.mFlags |= 0x800000ULL;
						u32 materialFlags[5];
						materialFlags[0] = act->mTarget->mStatus.mFlags & 0x800000;
						materialFlags[1] = act->mTarget->mStatus.mFlags & 0x200000;
						materialFlags[2] = act->mTarget->mStatus.mFlags & 0x40;
						materialFlags[3] = act->mTarget->mStatus.mFlags & 0x20000;
						materialFlags[4] = act->mTarget->mStatus.mFlags & 0x400000;
						act->mTarget->ApplyMaterialPresets(materialFlags);
					}
					act->mTarget->mScreenBoundsValid = 1;
					act->mTarget                     = NULL;
				}
			} else {
				act->mState = 4;
			}
		}
		break;
	case 6:
		if (anim != 9) {
			act->mOwner->SetAnim(9, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTargetState = 5;
		} else if (model->IsAnimDone()) {
			StandAfterLift(act->mOwner);
			act->mState = 0;
		}
		break;
	case 7:
	case 8:
	case 9:
		if (anim != 0x9F && anim != 0xA0 && anim != 0x14D && anim != 0x15C && anim != 0x15F && anim != 0x15A && anim != 0x15D
		    && anim != 0x15B && anim != 0x15E) {
			act->SetTarget(&act->mOwner->mPlug);
			XObjPlug* plug = static_cast<XObjPlug*>(act->mTarget);
			plug->mStatus.mFlags |= 0x0400000000000000ULL;
			plug->mConnection = 0;
			act->mYawOffset   = 0.0f;
			plug->SetRotationY(act->mOwner->mMoveRotate.y);
			plug->SetRotationX(0.0f);
		}
	case 11:
		if (anim != 0x9F && anim != 0xA0 && anim != 0x14D && anim != 0x15C && anim != 0x15F) {
			act->mOwner->ClearAnimQueue();
			if (act->mState == 7) {
				act->mOwner->SetAnim(0x9F, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTargetState = 6;
			} else if (act->mState == 8) {
				act->mOwner->SetAnim(0xA0, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTargetState = 8;
			} else {
				act->mOwner->SetAnim(0x14D, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTargetState = 11;
			}
		} else if (model->IsAnimDone()) {
			if (act->mState == 7) {
				StandAfterLift(act->mOwner, 1.0f);
				s32 last = act->mOwner->GetAnimEndFrame();
				if (last >= frames) {
					fn_800E3AE4(act->mOwner, last - frames);
				}
				act->mState = 0;
				if (act->mPlugTarget != NULL) {
					act->mPlugTarget->ReceivePlugPower(0.0f);
				}
			} else if (act->mState == 8) {
				act->mState = 13;
				act->mTimer = 0.2f * gRefreshRate;
			} else {
				act->mOwner->SetAnim(0x14F, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
				if (act->mPlugTarget != NULL) {
					InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, act->mPlugTarget, 1, 1, 0);
				}
				act->_84 = act->_88 = 0.0f;
				act->mState         = 16;
			}
		}
		break;
	case 10:
		break;
	case 12:
		if (anim != 0xAD) {
			act->mOwner->SetAnim(0xAD, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mOwner->UpdateAnim(0.0f);
			act->SetTarget(&act->mOwner->mPlug);
			act->mTargetState = 7;
			act->mYawOffset   = 0.0f;
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			s32 last = act->mOwner->GetAnimEndFrame();
			if (last >= frames) {
				fn_800E3AE4(act->mOwner, last - frames);
			}
			act->mState      = 4;
			act->mPlugTarget = NULL;
		}
		break;
	case 13:
		if ((act->mTimer -= frames) <= 0.0f) {
			act->mTimer = 0.0f;
			if (act->mPlugTarget != NULL && !act->mPlugTarget->ReceivePlugPower(0.0f)) {
				act->mState = 15;
				break;
			}
			act->mOwner->SetAnim(0xAB, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = 14;
			if (act->mPlugTarget != NULL && act->mPlugTarget->GetItem() == 0) {
				gGame.mSubwin.mRectX = gGame.mSubwin.mRectY = gGame.mSubwin.mRectWidth = gGame.mSubwin.mRectHeight = NAN;
				nw4r::g3d::ResNode node = act->mOwner->mPlug.FindResNode("plug_model");
				Vec at                  = *act->mOwner->GetPos() + (*act->mPlugTarget->GetPos() - *act->mOwner->GetPos()) * 0.3f;
				at.y = act->mOwner->GetPos()->y + 0.8f * (act->mOwner->mPlug.GetWorldPos(node).y - act->mOwner->GetPos()->y);
				ConfigureSubwindowCamera(&gGame.mSubwin, at, act->mOwner->mMoveRotate.y - 45.0f * DEG2RAD, 24.0f * DEG2RAD, 100.0f, 8.0f);
				gGame.mSubwin.mEnabled      = TRUE;
				gGame.mSubwin.mFlags.mFlags = 0;
			}
		}
		break;
	case 14: {
		Params& params = act->mOwner->mParams;
		if (params.mBattery > 0.0f && params.mBattery / params.mMaxBattery > 0.2f) {
			if (anim != 0xAB) {
				act->mOwner->SetAnim(0xAB, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		} else if (anim != 0xAE) {
			act->mOwner->SetAnim(0xAE, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		if (act->mPlugTarget != NULL) {
			act->mBatteryCost = frames * (((s32)GetPlayerActionParameter(9) / 100.0f) / gRefreshRate);
			if (!act->mPlugTarget->ReceivePlugPower(act->mBatteryCost)) {
				act->mBatteryCost = 0.0f;
				act->mState       = 15;
			}
		}
		break;
	}
	case 15:
		if (anim != 0xAC) {
			act->mOwner->SetAnim(0xAC, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mOwner->UpdateAnim(0.0f);
			act->mTargetState      = 10;
			gGame.mSubwin.mEnabled = FALSE;
			if (act->mPlugTarget != NULL && GetObjData(&act->mPlugTarget->mCoord)->mCategory == 9) {
				static_cast<XObjLeticker*>(act->mPlugTarget)->OnUnplugged();
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState      = 4;
			act->mPlugTarget = NULL;
		}
		break;
	case 16: {
		f32 angle = atan2(-gWiiPads[0].mStick.y, -gWiiPads[0].mStick.x);
		if (angle < act->_88) {
			act->_88 = angle;
		} else if (angle > act->_88 && act->_88 < 0.0f) {
			act->_88 += DEG2RAD * frames;
			if (act->_88 > 0.0f) {
				act->_88 = 0.0f;
			}
		}
		if (angle < act->_88) {
			angle = act->_88;
		}
		if (angle > act->_88 + HALF_PI) {
			angle = act->_88 + HALF_PI;
		}
		act->_80  = angle;
		f32 delta = angle - act->_88;
		if (act->_84 < delta) {
			act->_84 += 2.0f * DEG2RAD * frames;
			if (act->_84 > delta) {
				act->_84 = delta;
			}
		} else if (act->_84 > delta) {
			act->_84 -= 3.0f * DEG2RAD * frames;
			if (act->_84 < delta) {
				act->_84 = delta;
			}
		}
		f32 progress = act->_84 / HALF_PI;
		if (progress > 0.0f) {
			if (anim != 0x150) {
				act->mOwner->SetAnim(0x150, FALSE, 0.0f, 0.0f, 0.0f, 15.0f);
				if (act->mPlugTarget != NULL) {
					act->mPlugTarget->SetAnim(8, FALSE, 0.0f, 0.0f, 0.0f, 15.0f);
				}
			}
			f32 animFrame = progress * act->mOwner->GetAnimEndFrame();
			fn_800E3AE4(act->mOwner, animFrame);
			if (act->mPlugTarget != NULL) {
				for (s32 i = 0; i < 6; ++i) {
					nw4r::g3d::AnmObj* anm = act->mPlugTarget->mObject.m_pScnMdl->GetAnmObj((nw4r::g3d::ScnMdlSimple::AnmObjType)i);
					if (anm != NULL) {
						anm->SetFrame(animFrame);
					}
				}
			}
		} else if (anim != 0x14F) {
			act->mOwner->SetAnim(0x14F, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			if (act->mPlugTarget != NULL) {
				act->mPlugTarget->SetAnim(8, FALSE, 0.0f, 0.0f, 0.0f, 15.0f);
			}
		}
		break;
	}
	case 17:
		if (anim != 0x151) {
			act->mOwner->SetAnim(0x151, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			if (act->mPlugTarget != NULL) {
				act->mPlugTarget->SetAnim(9, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = act->mTargetState        = 4;
			act->mPlugTarget                       = NULL;
			((XObjPlug*)act->mTarget)->mConnection = 0;
		}
		break;
	case 18:
		if (anim != 0x14E) {
			act->mOwner->SetAnim(0x14E, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mOwner->UpdateAnim(0.0f);
			act->mTargetState = 13;
			if (act->mPlugTarget != NULL) {
				act->mPlugTarget->SetAnim(0, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState      = 4;
			act->mPlugTarget = NULL;
		}
		break;
	case 19:
		if (anim != 0xAC) {
			act->mOwner->SetAnim(0xAC, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mOwner->UpdateAnim(0.0f);
			act->mTargetState = 13;
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState      = 4;
			act->mPlugTarget = NULL;
		}
		break;
	case 20:
		if (anim != 10) {
			act->mOwner->SetAnim(10, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTargetState = 14;
			if (act->mContactEffect) {
				fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mContactEffectId, FALSE);
				act->mContactEffect = NULL;
			}
			if (act->mToolEffect) {
				fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mToolEffectId, FALSE);
				act->mContactEffect = NULL;
			}
		} else if (model->IsAnimDone()) {
			act->mState       = 0;
			act->mTargetState = 15;
			StandAfterLift(act->mOwner);
			if (act->mTarget != NULL && act->mTarget->GetCategory() == 8) {
				s8 sound = GetItemSoundIndex(act->mTarget->GetItem(), 1);
				if (sound >= 0) {
					PlayWiiSoundEffect(&gGame.mSound, GetItemReleaseSoundId(sound), 1.0f, 0.0f);
				}
			}
		}
		break;
	case 21:
		if (act->mPendingItemId >= 0) {
			act->mPendingItem
			    = SpawnObjectFromPlacement(&gGame.mXObjs, &CoordInfo(GetStageObjectPlacementByIndex(act->mPendingItemId)), 0, TRUE);
		} else {
			act->mPendingItem = NULL;
		}
		act->mState = 22;
	case 22:
		if (act->mPendingItem != NULL) {
			if (act->mPendingItem->mStatus.mFlags & 0x0040000000000000ULL) {
				break;
			}
			act->mPendingItem->mStatus.mFlags |= 0x0001000000000000ULL;
			gGame.SetStatusFlags(0x1000);
		}
		act->mState = 23;
	case 23:
		if (anim != 11) {
			act->mOwner->SetAnim(11, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mTargetState = 3;
			if (IsLiftTargetPlug(act)) {
				act->mTarget->mStatus.mFlags &= ~0x0400000000000000ULL;
				act->mTarget = NULL;
			}
			if (act->mPendingItemId >= 0 && act->mPendingItem != NULL) {
				act->mPendingItem->mStatus.mFlags |= 0x0400000000000000ULL;
				act->mPendingItem->SetScale(0.0f);
				act->SetTarget(act->mPendingItem);
				s32 count      = RemoveInventoryItemCount(&act->mOwner->mParams.mInventory, act->mTarget->GetItem(), 1);
				s16 difference = count - GetStageCollectionFlagBase(0);
				if (difference > 0) {
					act->mPendingItem->mPlacementParam1 = difference;
				}
				act->mPendingItemId = -1;
				if (IsCarryingSquirter(act)) {
					ApplyPlayerItemTintToTarget(act);
				}
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = act->mTargetState = 4;
		}
		break;
	case 24:
		if (anim != 0xDD) {
			act->mOwner->SetAnim(0xDD, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTargetState = 16;
		} else if (model->IsAnimDone()) {
			StandAfterLift(act->mOwner);
			act->mState       = 0;
			act->mTargetState = 17;
		}
		break;
	case 25:
		if (act->mPendingItemId >= 0) {
			act->mPendingItem
			    = SpawnObjectFromPlacement(&gGame.mXObjs, &CoordInfo(GetStageObjectPlacementByIndex(act->mPendingItemId)), 0, TRUE);
		} else {
			act->mPendingItem = NULL;
		}
		act->mState = 26;
	case 26:
		if (act->mPendingItem != NULL) {
			if (act->mPendingItem->mStatus.mFlags & 0x0040000000000000ULL) {
				break;
			}
			act->mPendingItem->mStatus.mFlags |= 0x0001000000000000ULL;
			gGame.SetStatusFlags(0x1000);
		}
		act->mState = 27;
	case 27:
		if (anim != 0xEC) {
			act->mOwner->SetAnim(0xEC, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mTargetState = 18;
			if (IsLiftTargetPlug(act)) {
				act->mTarget->mStatus.mFlags &= ~0x0400000000000000ULL;
				act->mTarget = NULL;
			}
			if (act->mPendingItemId >= 0 && act->mPendingItem != NULL) {
				act->mPendingItem->mStatus.mFlags |= 0x0400000000000000ULL;
				act->mPendingItem->SetScale(0.0f);
				act->SetTarget(act->mPendingItem);
				act->mPendingItemId = -1;
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState       = 4;
			act->mTargetState = 19;
		}
		break;
	case 28:
		if (act->mOwner->mTumble.mState == 9) {
			act->mState = 4;
		} else if (anim != 0x152) {
			act->mOwner->SetAnim(0x152, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		} else if (act->mOwner->GetAnimFrame() >= 10.0f && !(gWiiPointer.mButton & 0x0001000000000010ULL)) {
			act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = 4;
		} else if (act->mOwner->IsAnimDone()) {
			act->mOwner->SetAnim(0x153, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = 29;
			InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 1, 1, 3);
		}
		break;
	case 29:
		if (act->mOwner->mTumble.mState == 9) {
			act->mState = 4;
		} else if (nw4r::math::FAbs(gWiiPointer.mRemoteAcceleration[0].z - gWiiPointer.mRemoteAcceleration[1].z) >= 0.2f
		           && gWiiPointer.mRemoteAcceleration[0].z * gWiiPointer.mRemoteAcceleration[1].z < 0.0f) {
			act->mOwner->SetAnim(0x895, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTarget->SetAnim(1, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState        = 31;
			act->mCheckContact = TRUE;
			InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 3);
		} else {
			if (anim == 0x152) {
				if (act->mOwner->IsAnimDone()) {
					act->mOwner->SetAnim(0x153, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
				}
			} else if (anim == 0x895) {
				if (act->mOwner->IsAnimDone()) {
					act->mOwner->SetAnim(0x153, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
					if (act->mContactEffect) {
						fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mContactEffectId, FALSE);
						act->mContactEffect = NULL;
					}
				}
				if (act->mCheckContact && frame > 6.0f) {
					Vec position = act->mTarget->GetJointPos("null");
					if (CheckCarriedObjectContacts(act, &position, 3.0f, 1.0f, TRUE, FALSE, FALSE, NULL)) {
						act->mCheckContact = FALSE;
					}
				}
				if (!act->mContactEffect) {
					act->mContactEffectId = 0x1D;
					act->mContactEffect   = StartLiftEffect(act->mContactEffectId, act->mTarget->GetWorldMtx("null"));
				}
			} else if (act->mContactEffect) {
				fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mContactEffectId, FALSE);
				act->mContactEffect = NULL;
				InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 1, 1, 3);
			}
			if (!(gWiiPointer.mButton & 0x0001000000000010ULL) || gGame.mEvt.mData.mScript != NULL || IsPlayerBlockingEvents(act->mOwner)) {
				act->mState = 30;
				InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 3);
			} else if (act->mOwner->mHang.mState != 0 || act->mOwner->mJump.mState != 0 || act->mOwner->mTumble.mState != 0) {
				act->mState = 4;
				InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 3);
			}
		}
		break;
	case 30:
		if (act->mOwner->mTumble.mState == 9) {
			act->mState = 4;
		} else if (anim != 0x154) {
			act->mOwner->SetAnim(0x154, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		} else if (act->mOwner->IsAnimDone()) {
			act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = 4;
		}
		break;
	case 31:
		if (act->mOwner->mTumble.mState == 9) {
			act->mState = 4;
		} else if (frame > 4.0f) {
			act->mState  = 29;
			Vec position = act->mTarget->GetJointPos("null");
			if (CheckCarriedObjectContacts(act, &position, 3.0f, 1.0f, TRUE, FALSE, FALSE, NULL)) {
				act->mCheckContact = FALSE;
			}
		}
		break;
	case 32:
		act->mOwner->SetAnim(0x8B7, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		act->mTarget->SetAnim(5, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		act->mState = 33;
		break;
	case 33:
		switch (act->mOwner->GetAnimId()) {
		case 0x8B7:
			if (model->IsAnimDone()) {
				Vec position = *act->mOwner->GetPos();
				position.x += 3.0f * (f32)sin(act->mOwner->mMoveRotate.y);
				position.z += 3.0f * (f32)cos(act->mOwner->mMoveRotate.y);
				BOOL hit = FALSE;
				for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
					XObj* object = gGame.mXObjs.mObjects[i];
					if (!(object->mStatus.mFlags & 1) || !(object->mStatus.mFlags & 0x10000)) {
						continue;
					}
					const Vec* objectPos = object->GetPos();
					f32 dx               = objectPos->x - position.x;
					f32 dz               = objectPos->z - position.z;
					if (nw4r::math::FSqrt(dx * dx + dz * dz) > 100.0f + (1.0f + object->mFloorXZExtent[0])) {
						continue;
					}
					if (!(object->mStatus.mFlags & 0x40000000000ULL)) {
						continue;
					}
					CVec push, contact;
					if ((object->TestFloorCollision(&position, &position, 1.0f, 1.0f, &push, &contact, NULL, 0) & 3) == 3) {
						hit = TRUE;
						break;
					}
				}
				if (hit) {
					act->mOwner->SetAnim(0x156, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
					act->mTarget->SetAnim(9, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
					InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 1, 1, 2);
				} else {
					CheckCarriedObjectContacts(act, &position, 1.0f, 1.0f, TRUE, FALSE, FALSE, NULL);
					act->mOwner->SetAnim(0x8AF, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
					act->mTarget->SetAnim(3, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
					act->mState = 4;
					PlayWiiSoundEffect(&gGame.mSound, 0x17D, 1.0f, 0.0f);
					CVec pos               = act->mTarget->GetJointPos("null");
					CVec scale             = act->mTarget->GetJointScale(act->mTarget->GetRootResNode());
					Vec rot                = { 0.0f, 0.0f, 0.0f };
					EffectInstance* effect = fn_800A11A4((EffectInstance*)&gGame.mEvtPtcl, 0x2E, 1);
					if (effect != NULL) {
						effect->pos   = pos;
						effect->rot   = rot;
						effect->scale = scale;
						UpdateEffectMtx(effect);
					}
				}
			}
			break;
		case 0x155:
			if (gWiiPointer.mButton & 0x0001000000000010ULL) {
				if (model->IsAnimDone()) {
					act->mOwner->SetAnim(0x156, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
					act->mTarget->SetAnim(9, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				}
			} else {
				act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mState = 4;
			}
			break;
		case 0x156:
			if ((gWiiPointer.mButton & 0x0001000000000010ULL) && gGame.mEvt.mData.mScript == NULL && !IsPlayerBlockingEvents(act->mOwner)) {
				if ((gWiiPointer.mButton & 0x0C00000000000000ULL)
				    || (nw4r::math::FAbs(gWiiPointer.mRemoteAcceleration[0].y - gWiiPointer.mRemoteAcceleration[1].y) > 0.6f
				        && gWiiPointer.mRemoteAcceleration[0].y < 0.0f && gWiiPointer.mRemoteAcceleration[1].y < 0.0f
				        && gWiiPointer.mRemoteAcceleration[2].y < 0.0f && gWiiPointer.mRemoteAcceleration[3].y < 0.0f
				        && gWiiPointer.mRemoteAcceleration[4].y < 0.0f)) {
					act->mOwner->SetAnim(0x157, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
					act->mTarget->SetAnim(10, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
					Vec position = *act->mOwner->GetPos();
					position.x += 3.0f * (f32)sin(act->mOwner->mMoveRotate.y);
					position.z += 3.0f * (f32)cos(act->mOwner->mMoveRotate.y);
					CheckCarriedObjectContacts(act, &position, 1.0f, 1.0f, TRUE, FALSE, FALSE, NULL);
					InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 2);
				}
			} else {
				act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mState = 4;
				InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 2);
			}
			break;
		case 0x157:
			if (model->IsAnimDone()) {
				act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(1, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mState = 4;
			}
			break;
		default:
			act->mState = 4;
			break;
		}
		break;
	case 34:
		if (anim != 0x8B1) {
			act->mOwner->SetAnim(0x8B1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTarget->SetAnim(4, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mUseEffect = NULL;
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(0x8B2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTarget->SetAnim(1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = 35;
		} else if (act->mOwner->GetAnimFrame() > 10.0f && !act->mUseEffect) {
			act->mUseEffectId = 0x2F;
			act->mUseEffect   = StartLiftEffect(act->mUseEffectId, act->mOwner->GetWorldMtx());
		}
		break;
	case 35:
		break;
	case 36:
		if (anim != 0x8B3) {
			act->mOwner->SetAnim(0x8B3, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTarget->SetAnim(1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(8, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = 4;
		}
		break;
	case 37:
		PutAwayLiftedObject(act);
		break;
	case 38: {
		f32 angle = act->mOwner->mMoveRotate.y;
		Vec point = *act->mOwner->GetPos();
		point.x += 2.0f * (f32)sin(angle);
		point.z += 2.0f * (f32)cos(angle);
		if (CheckCarriedObjectContacts(act, &point, 2.0f, 1.0f, TRUE, FALSE, FALSE, NULL)) {
			act->mOwner->mSquirterContent = 0;
			act->mOwner->mItemTintWord    = -1;
			act->mOwner->SetAnim(0x8D2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTarget->SetAnim(17, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		} else {
			point.x += 2.0f * (f32)sin(angle);
			point.z += 2.0f * (f32)cos(angle);
			point.y += 7.0f;
			if (CheckCarriedObjectContacts(act, &point, 2.0f, 3.0f, TRUE, FALSE, FALSE, NULL)) {
				act->mOwner->mSquirterContent = 0;
				act->mOwner->mItemTintWord    = -1;
				act->mOwner->SetAnim(0x8C1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(10, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		}
		s32 squirtAnim = act->mOwner->GetAnimId();
		if (squirtAnim != 0x8D2 && squirtAnim != 0x8C1) {
			s16 count       = (s16)GetOwnedInventoryItemCount(&act->mOwner->mParams, 0x38);
			s32 chargeLevel = sSquirterChargeLevels[count];
			if (chargeLevel == 3) {
				act->mOwner->SetAnim(0x8C2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(11, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			} else if (chargeLevel == 2) {
				act->mOwner->SetAnim(0x8C3, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(12, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			} else if (chargeLevel == 1) {
				act->mOwner->SetAnim(0x8C4, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(13, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			} else if (count <= 1) {
				act->mOwner->mSquirterContent = 0;
				act->mOwner->mItemTintWord    = -1;
				act->mOwner->SetAnim(0x8C5, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(14, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		}
		act->mTarget->UpdateAnim(frames);
		act->mState        = 39;
		act->mCheckToolHit = TRUE;
		break;
	}
	case 39:
		if (model->IsAnimDone()) {
			BOOL finished = FALSE;
			s16 count     = (s16)(GetOwnedInventoryItemCount(&act->mOwner->mParams, 0x38) - 1);
			if (anim == 0x8C2) {
				if (sSquirterChargeLevels[count] == 3) {
					act->mTarget->SetAnim(4, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				} else {
					act->mTarget->SetAnim(3, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				}
				SetOrAddInventoryItemCount(&act->mOwner->mParams.mInventory, 0x38, count, FALSE);
				finished = TRUE;
			} else if (anim == 0x8C3) {
				if (sSquirterChargeLevels[count] == 2) {
					act->mTarget->SetAnim(3, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				} else {
					act->mTarget->SetAnim(2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				}
				SetOrAddInventoryItemCount(&act->mOwner->mParams.mInventory, 0x38, count, FALSE);
				finished = TRUE;
			} else if (anim == 0x8C4) {
				if (sSquirterChargeLevels[count] == 1) {
					act->mTarget->SetAnim(2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				} else {
					act->mTarget->SetAnim(1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				}
				SetOrAddInventoryItemCount(&act->mOwner->mParams.mInventory, 0x38, count, FALSE);
				finished = TRUE;
			} else if (anim == 0x8C5) {
				act->mTarget->SetAnim(1, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				finished = TRUE;
			} else if (anim == 0x8D2) {
				act->mOwner->SetAnim(0x8C0, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(9, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x8C0) {
				act->mOwner->SetAnim(0x8D3, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTarget->SetAnim(18, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x8D3) {
				act->mTarget->SetAnim(4, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				SetOrAddInventoryItemCount(&act->mOwner->mParams.mInventory, 0x38, 11, FALSE);
				finished = TRUE;
			} else if (anim == 0x8C1) {
				act->mTarget->SetAnim(4, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				SetOrAddInventoryItemCount(&act->mOwner->mParams.mInventory, 0x38, 11, FALSE);
				finished = TRUE;
			}
			act->mTarget->UpdateAnim(frames);
			if (finished) {
				act->mOwner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mState = 4;
				if (act->mToolEffect) {
					fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mToolEffectId, FALSE);
					act->mToolEffect = NULL;
				}
			}
		} else if (anim == 0x8C2 || anim == 0x8C3 || anim == 0x8C4 || anim == 0x8C5) {
			if (act->mCheckToolHit) {
				nw4r::g3d::ResNode atari = act->mTarget->FindResNode("atari");
				nw4r::g3d::ResNode saki  = act->mTarget->FindResNode("saki");
				CVec pos                 = act->mTarget->GetJointPos(atari);
				f32 distance             = (pos - act->mTarget->GetJointPos(saki)).Length();
				if (distance > 0.1f) {
					CVec scale = act->mTarget->GetJointScale(atari);
					Vec hit;
					if (CheckCarriedObjectContacts(act, &pos, scale.x, 0.5f * scale.y, FALSE, TRUE, TRUE, &hit)) {
						act->mCheckToolHit = FALSE;
						if (act->mToolEffect) {
							fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mToolEffectId, FALSE);
							act->mToolEffect = NULL;
						}
						hit.x += scale.x * (f32)sin(act->mOwner->mMoveRotate.y);
						hit.z += scale.x * (f32)cos(act->mOwner->mMoveRotate.y);
						Vec rot                = { 0.0f, 0.0f, 0.0f };
						Vec sc                 = { 1.0f, 1.0f, 1.0f };
						EffectInstance* effect = fn_800A11A4((EffectInstance*)&gGame.mEvtPtcl, 0x5A, 1);
						if (effect != NULL) {
							effect->pos   = hit;
							effect->rot   = rot;
							effect->scale = sc;
							UpdateEffectMtx(effect);
						}
					}
					if (act->mCheckToolHit && !act->mToolEffect) {
						act->mToolEffectId = -1;
						nw4r::g3d::ResNode attachment;
						if (anim == 0x8C5) {
							if (frame > 10.0f) {
								attachment         = saki;
								act->mToolEffectId = 0x42;
							}
						} else {
							attachment         = atari;
							act->mToolEffectId = 0x3C;
						}
						if (act->mToolEffectId >= 0) {
							act->mToolEffect = StartLiftEffect(act->mToolEffectId, act->mTarget->GetWorldMtx(attachment));
						}
						if (act->mToolEffect && anim != 0x8C5) {
							nw4r::ef::ResEmitter emitter = nw4r::ef::Resource::GetInstance()->GetEmitterIndexOf(act->mToolEffectId, NULL);
							if (emitter.IsValid()) {
								nw4r::ef::ResParticleParameterDesc desc = emitter.GetParticleParameterDesc();
								if (desc.IsValid()) {
									desc.SetColor(0, 0, gGame.GetPlayer()->mItemTint);
								}
							}
						}
					}
				}
			}
		} else {
			ApplyPlayerItemTintToTarget(act);
		}
		break;
	}
}

/**
 * @note Address: 0x800F9EC0
 * @note Size: 0x2C54
 */
// NONMATCHING: all calls match (including all 14 out-of-line GetLiftTargetContactOffset sites); remaining
// differences are vector temporaries, stack layout and scheduling
void UpdateHeldObject(XActLift* act, u32 frames)
{
	if (!act->mTargetState) {
		return;
	}
	XObj* obj = act->mTarget;
	if (obj == NULL || !(obj->mStatus.mFlags & 1)) {
		return;
	}
	f32 frame = act->mOwner->GetAnimFrame();
	f32 end   = act->mOwner->GetAnimEndFrame();
	switch (act->mTargetState) {
	case 1: {
		obj->mStatus.mFlags |= 0x0400000000000000ULL;
		act->mLiftStartOffset.Set(*obj->GetPos() - fn_800E5A2C(act->mOwner));
		act->mYawOffset = obj->mMoveRotate.y - act->mOwner->mMoveRotate.y;
		obj->SetPos(fn_800E5A2C(act->mOwner) - act->mLiftStartOffset * (1.0f - frame / end));
		if (obj->GetPool() == 24) {
			act->mYawOffset = 0.0f;
			obj->SetRotateY(act->mYawOffset + act->mOwner->mMoveRotate.y, DEG2RAD * 6.0f);
			obj->SetRotationX(0.0f);
			((XObjPlug*)obj)->mConnection = 0;
		}
		if (obj->GetPool() == 8 && obj->GetItem() == 22) {
			act->mYawOffset = 0.0f;
			obj->SetRotateY(act->mYawOffset + act->mOwner->mMoveRotate.y, DEG2RAD * 6.0f);
		}
		act->mTargetState = 2;
	}
	case 2: {
		Vec offset   = GetLiftTargetContactOffset(act, obj);
		f32 progress = 2.0f * (frame / end);
		if (progress > 1.0f) {
			progress = 1.0f;
		}
		obj->SetPos((fn_800E5A2C(act->mOwner) + act->mLiftStartOffset * (1.0f - progress)) - CVec(offset) * progress);
		break;
	}
	case 3:
		if (IsCarryingToothbrush(act) || IsCarryingSpoon(act) || IsCarryingSquirter(act)) {
			obj->SetBaseMtx(act->mOwner->GetWorldMtx(act->mOwner->FindResNode("carry_obj_nll")));
			if (IsCarryingSpoon(act)) {
				obj->SetAnim(4, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (IsCarryingSquirter(act)) {
				obj->SetAnim(sSquirterChargeLevels[(s16)GetOwnedInventoryItemCount(&act->mOwner->mParams, 0x38)] + 5, TRUE, 0.0f, 1.0f,
				             0.0f, 15.0f);
			}
		} else {
			obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
			Vec scale = act->mOwner->GetJointScale(act->mOwner->FindResNode("carry_obj_nll"));
			obj->SetScale(GetStagePlacementScale(obj) * scale);
			act->mYawOffset = 0.0f;
			obj->SetRotationY(act->mYawOffset + act->mOwner->mMoveRotate.y);
			if (IsCarryingMug(act)) {
				obj->SetAnim(2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		}
		break;
	case 4:
		if (IsCarryingToothbrush(act) || IsCarryingSpoon(act) || IsCarryingSquirter(act)) {
			obj->SetBaseMtx(act->mOwner->GetWorldMtx(act->mOwner->FindResNode("carry_obj_nll")));
			s32 id;
			switch (act->mOwner->GetAnimId()) {
			case 0x895:
				id = 1;
				break;
			case 0x8B7:
				id = 5;
				break;
			case 0x8AE:
				id = 2;
				break;
			case 0x8AF:
				id = 3;
				break;
			case 0x8C5:
				id = 14;
				break;
			case 0x8C0:
				id = 9;
				break;
			case 0x8D2:
				id = 17;
				break;
			case 0x8D3:
				id = 18;
				break;
			case 0x8C1:
				id = 10;
				break;
			case 0x8C2:
				id = 11;
				break;
			case 0x8C3:
				id = 12;
				break;
			case 0x8C4:
				id = 13;
				break;
			case 0x155:
				id = 8;
				break;
			case 0x156:
				id = 9;
				break;
			case 0x157:
				id = 10;
				break;
			case 0xE0:
				if (IsCarryingToothbrush(act)) {
					id = 0;
				} else if (IsCarryingSpoon(act)) {
					id = 1;
				} else if (IsCarryingSquirter(act)) {
					id = sSquirterChargeLevels[(s16)GetOwnedInventoryItemCount(&act->mOwner->mParams, 0x38)] + 1;
				}
				break;
			case 0xCA:
				if (IsCarryingToothbrush(act)) {
					id = 3;
				} else if (IsCarryingSpoon(act)) {
					id = 4;
				} else if (IsCarryingSquirter(act)) {
					id = sSquirterChargeLevels[(s16)GetOwnedInventoryItemCount(&act->mOwner->mParams, 0x38)] + 5;
				}
				break;
			default:
				if (IsCarryingToothbrush(act)) {
					id = 0;
				} else if (IsCarryingSpoon(act)) {
					id = 1;
				} else if (IsCarryingSquirter(act)) {
					id = sSquirterChargeLevels[(s16)GetOwnedInventoryItemCount(&act->mOwner->mParams, 0x38)] + 1;
				}
				break;
			}
			obj->SetAnim(id, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			break;
		}
		obj->SetRotationY(act->mYawOffset + act->mOwner->mMoveRotate.y);
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (!IsLiftTargetPlug(act) && IsCarryingMug(act)) {
			s32 id;
			if (act->mState == 34) {
				id = 4;
			} else {
				switch (act->mOwner->GetAnimId()) {
				case 12:
					id = 8;
					break;
				case 0x88:
					id = 9;
					break;
				case 13:
					id = 10;
					break;
				default:
					id = 1;
					break;
				}
			}
			obj->SetAnim(id, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		break;
	case 5: {
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (act->mOwner->GetAnimFrame() < 24.0f) {
			break;
		}
		obj->SetTranslateY(act->mOwner->GetPos()->y);
		f32 radius = act->mOwner->GetScale()->x * GetFloorExtent(&act->mOwner->mFloors, 0).x;
		f32 height = act->mOwner->GetCollisionHeight();
		CVec push, contact;
		if (obj->TestFloorCollision(act->mOwner->GetPos(), act->mOwner->GetPos(), radius, height, &push, &contact, NULL, 0) & 1) {
			f32 distance = PSVECDistance(act->mOwner->GetPos(), &contact);
			obj->SetTranslateX(distance * (f32)sin(act->mOwner->mMoveRotate.y) + obj->GetPos()->x);
			obj->SetTranslateZ(distance * (f32)cos(act->mOwner->mMoveRotate.y) + obj->GetPos()->z);
		}
		if (obj->GetPool() == 24) {
			PlayWiiSoundEffect(&gGame.mSound, 0xA6, 1.0f, 0.0f);
		} else if (obj->GetPool() != 8) {
			PlayWiiSoundEffect(&gGame.mSound, GetMaterialSoundId(0), 1.0f, 0.0f);
		}
		obj->mStatus.mFlags &= ~0x0400000000000000ULL;
		act->mTarget = NULL;
		break;
	}
	case 6:
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (obj->GetPool() == 24) {
			if (act->mOwner->IsAnimDone()) {
				act->mTarget = NULL;
			} else if (!((XObjPlug*)obj)->mConnection && act->mOwner->GetAnimFrame() >= 90.0f) {
				((XObjPlug*)obj)->mConnection = act->mPlugConnection | 0x10000;
				obj->mStatus.mFlags &= ~0x0400000000000000ULL;
			} else if (!((XObjPlug*)obj)->mConnection && act->mOwner->GetAnimFrame() >= 34.0f && act->mPlugConnection == 0x200) {
				((XObjPlug*)obj)->mPlugRot = -40.0f * DEG2RAD;
			}
		}
		break;
	case 7:
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (obj->GetPool() == 24) {
			if (act->mOwner->IsAnimDone()) {
				act->mTargetState = 4;
			} else if (act->mOwner->GetAnimFrame() >= 80.0f) {
				((XObjPlug*)obj)->mPlugRot = 0.0f;
			} else if (((XObjPlug*)obj)->mConnection && act->mOwner->GetAnimFrame() >= 76.0f) {
				((XObjPlug*)obj)->mConnection = 0;
				obj->mStatus.mFlags |= 0x0400000000000000ULL;
			}
		}
		break;
	case 8:
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (obj->GetPool() == 24) {
			if (act->mOwner->IsAnimDone()) {
				act->mTargetState = 9;
				if (!((XObjPlug*)obj)->mConnection) {
					((XObjPlug*)obj)->mConnection = -1;
				}
			} else if (!((XObjPlug*)obj)->mConnection && act->mOwner->GetAnimFrame() >= 24.0f) {
				((XObjPlug*)obj)->mConnection = -1;
			}
		}
		break;
	case 10:
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (obj->GetPool() == 24) {
			if (act->mOwner->IsAnimDone()) {
				act->mTargetState = 4;
			} else if (((XObjPlug*)obj)->mConnection && act->mOwner->GetAnimFrame() >= 0.0f) {
				((XObjPlug*)obj)->mConnection = 0;
			}
		}
		break;
	case 11:
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (obj->GetPool() == 24) {
			if (act->mOwner->IsAnimDone()) {
				act->mTargetState = 12;
			} else if (!((XObjPlug*)obj)->mConnection && act->mOwner->GetAnimFrame() >= 24.0f) {
				((XObjPlug*)obj)->mConnection = 0x10400;
			}
		}
		break;
	case 12:
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		break;
	case 13:
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		if (obj->GetPool() == 24) {
			if (act->mOwner->IsAnimDone()) {
				act->mTargetState = 4;
			} else if (((XObjPlug*)obj)->mConnection && act->mOwner->GetAnimFrame() >= 0.0f) {
				((XObjPlug*)obj)->mConnection = 0;
			}
		}
		break;
	case 14:
		if (IsCarryingToothbrush(act) || IsCarryingSpoon(act) || IsCarryingSquirter(act)) {
			obj->SetBaseMtx(act->mOwner->GetWorldMtx(act->mOwner->FindResNode("carry_obj_nll")));
			if (IsCarryingSpoon(act)) {
				obj->SetAnim(4, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (IsCarryingSquirter(act)) {
				obj->SetAnim(sSquirterChargeLevels[(s16)GetOwnedInventoryItemCount(&act->mOwner->mParams, 0x38)] + 5, TRUE, 0.0f, 1.0f,
				             0.0f, 15.0f);
			}
		} else {
			obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
			Vec scale = act->mOwner->GetJointScale(act->mOwner->FindResNode("carry_obj_nll"));
			obj->SetScale(GetStagePlacementScale(obj) * scale);
			if (IsCarryingMug(act)) {
				obj->SetAnim(3, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		}
		break;
	case 15:
		if ((obj->mStatus.mFlags & 0x10001ULL) == 0x10001ULL && obj->GetPool() == 8) {
			SetOrAddInventoryItemCount(&gGame.GetPlayer()->mParams.mInventory, obj->GetItem(), 1, TRUE);
			((XObjItem*)obj)->SetFlag();
			obj->mStatus.mFlags &= ~1ULL;
		} else {
			obj->Release();
			act->mTarget = NULL;
		}
		break;
	case 16:
	case 18: {
		Vec offset = GetLiftTargetContactOffset(act, obj);
		Mtx trans, world;
		PSMTXTrans(trans, offset.x, -offset.y, offset.z);
		PSMTXConcat(act->mOwner->GetWorldMtx("carry_obj_nll"), trans, world);
		obj->SetBaseMtx(world);
		Vec value = { world[0][3], world[1][3], world[2][3] };
		obj->SetPos(value);
		HSD_MtxGetScale(world, &value);
		obj->SetScale(value);
		break;
	}
	case 17:
		if ((obj->mStatus.mFlags & 0x10001ULL) == 0x10001ULL && obj->GetPool() == 8) {
			((XObjItem*)obj)->SetFlag();
			obj->mStatus.mFlags &= ~1ULL;
		} else {
			obj->Release();
			act->mTarget = NULL;
		}
		break;
	case 19: {
		obj->ClearBaseMtx();
		act->mYawOffset = 0.0f;
		obj->SetRotationY(act->mYawOffset + act->mOwner->mMoveRotate.y);
		obj->SetPos(fn_800E5A2C(act->mOwner) - GetLiftTargetContactOffset(act, obj));
		Vec scale = act->mOwner->GetJointScale(act->mOwner->FindResNode("carry_obj_nll"));
		obj->SetScale(GetStagePlacementScale(obj) * scale);
		act->mTargetState = 4;
		break;
	}
	case 20:
		if ((obj->mStatus.mFlags & 0x10001ULL) == 0x10001ULL) {
			if (obj->IsAnimDone()) {
				obj->mStatus.mFlags &= ~1ULL;
			}
		} else {
			obj->Release();
			act->mTarget = NULL;
		}
		break;
	}
}

/**
 * @note Address: 0x800FCB14
 * @note Size: 0xB8
 */
// NONMATCHING: five return-type/lifetime forms tried; retail loads the placement and CVec vtable
// before the prologue, while this build schedules them after it; the six conversions otherwise match
CVec GetStagePlacementScale(const XObj* obj)
{
	return CVec(GetPlacementScale(obj->mCoord.mPlacement));
}

/**
 * @note Address: 0x800FCBCC
 * @note Size: 0x150
 */
Vec GetLiftTargetContactOffset(const XActLift* act, XObj* target)
{
	// a plug (24) is held by its end joint
	if (target->GetPool() == 24) {
		CVec pos = target->GetWorldPos("plug_model");
		return pos - *target->GetPos();
	}
	Vec offset = *target->GetPos() * -1.0f;
	return GetFloorContactPosition(target, act->mTargetFloor, &offset);
}

/**
 * @note Address: 0x800FCD1C
 * @note Size: 0xD4
 */
// NONMATCHING: retail compares the state with 28 to 31 one at a time, this build folds the test into one range
// compare
void fn_800FCD1C(XActLift* act)
{
	if (act->mState == 28 || act->mState == 29 || act->mState == 30 || act->mState == 31) {
		act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		act->mState = 4;
		if (act->mContactEffect) {
			fn_800A12F8(gGame.mEvtPtcl.mEffects, act->mContactEffectId, FALSE);
			act->mContactEffect = NULL;
		}
		InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 3);
	}
}

/**
 * @note Address: 0x800FCDF0
 * @note Size: 0x70
 */
// NONMATCHING: retail compares the state with 32 and 33 one at a time, this build folds the test into one range
// compare
void fn_800FCDF0(XActLift* act)
{
	if (act->mState == 32 || act->mState == 33) {
		act->mOwner->SetAnim(0x894, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		act->mState = 4;
	}
}

/**
 * @note Address: 0x800FCE60
 * @note Size: 0x70
 */
// NONMATCHING: retail compares the state with 38 and 39 one at a time, this build folds the test into one range
// compare
void fn_800FCE60(XActLift* act)
{
	if (act->mState == 38 || act->mState == 39) {
		act->mOwner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		act->mState = 4;
	}
}

/**
 * @note Address: 0x800FCED0
 * @note Size: 0x47C
 */
// NONMATCHING: retail duplicates the TestFloorCollision/OnSquirterHit branch for checkEvent and checkOthers
BOOL CheckCarriedObjectContacts(XActLift* act, const Vec* pos, f32 radius, f32 height, BOOL checkItem, BOOL checkEvent, BOOL checkOthers,
                                Vec* result)
{
	BOOL found = FALSE;
	if (gGame.mEvt.mData.mScript != NULL) {
		return FALSE;
	}
	s32 item = act->mTarget->GetObjFlags();
	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
		XObj* object = gGame.mXObjs.mObjects[i];
		if (!(object->mStatus.mFlags & 1) || !(object->mStatus.mFlags & 0x10000))
			continue;
		CVec* objectPos = object->GetPos();
		f32 dz = objectPos->z - pos->z, dx = objectPos->x - pos->x;
		if (nw4r::math::FSqrt(dx * dx + dz * dz) > 100.0f + (radius + object->mFloorXZExtent[0]))
			continue;
		CVec hit, contact;
		if (checkItem && (object->mStatus.mFlags & 0x40000000000ULL)) {
			u32 touch = ProbeObjectFloor(object, CVec(pos->x, pos->y, pos->z), CVec(pos->x, pos->y, pos->z), radius, height, &hit, &contact,
			                             NULL);
			if ((touch & 3) == 3 && object->OnItemUsed(pos, item)) {
				found = TRUE;
				if (result)
					*result = contact;
			}
		}
		const bool receivesSquirterHit = (checkEvent && (object->mStatus.mFlags & 0x80000000000ULL))
		                              || (checkOthers && !(object->mStatus.mFlags & 0x2000000000000ULL)
		                                  && !(object->mStatus.mFlags & 0x100000) && object != act->mTarget && object != act->mOwner);
		if (receivesSquirterHit) {
			u32 touch = ProbeObjectFloor(object, CVec(pos->x, pos->y, pos->z), CVec(pos->x, pos->y, pos->z), radius, height, &hit, &contact,
			                             NULL);
			if ((touch & 3) == 3) {
				object->OnSquirterHit(&contact, act->mOwner->mSquirterContent, act->mOwner->mItemTintWord);
				found = TRUE;
				if (result)
					*result = contact;
			}
		}
	}
	return found;
}

/**
 * @note Address: 0x800FD34C
 * @note Size: 0x20
 */
void SetLiftPlugConnection(XActLift* act, u32 value, BOOL apply)
{
	act->mPlugConnection = value;
	if (apply) {
		act->mOwner->mPlug.mConnection = value | 0x10000;
	}
}

/**
 * @note Address: 0x800FD36C
 * @note Size: 0x250
 */
void XActHang::HandleInput(const CPadOne& pad, f32& moveWeight)
{
	mStickAway = FALSE;
	if (mState == 4) {
		f32 stick = -(f32)atan2(pad.mStick.x, pad.mStick.y);
		f32 angle = WrapAngle(stick + gGame.mMotionControlCamera.mCamera.mView.mAngle.y - mOwner->mMoveRotate.y);
		if (!(angle < 30 * DEG2RAD) && !(angle > 330 * DEG2RAD)) {
			mStickAway = TRUE;
		}
		moveWeight = 0.0f;
	} else if (mState == 5) {
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL) {
			// a climbs up if there is room, b lets go (9)
			if (gWiiPointer.Check(1)) {
				if (mTarget == NULL || (mTarget->mStatus.mFlags & 0x400000000ULL)) {
					TryLeaveHang(this);
					mMoveDirection = 0;
				}
				moveWeight = 0.0f;
			} else if (gWiiPointer.Check(2)) {
				mState         = 9;
				mMoveDirection = 0;
				moveWeight     = 0.0f;
			}
		}
	} else if (mState != 0) {
		moveWeight = 0.0f;
	}
}

/**
 * @note Address: 0x800FD5BC
 * @note Size: 0x4BC
 */
// climbs up from the ledge unless something stands where he would come up
void TryLeaveHang(XActHang* act)
{
	f32 radius = act->mOwner->GetScale()->x * GetFloorExtent(&act->mOwner->mFloors, 0).x;
	f32 halfHeight
	    = 0.5f
	    * (act->mOwner->GetScale()->x * (GetFloorCenterOffset(&act->mOwner->mFloors, 0).y + GetFloorExtent(&act->mOwner->mFloors, 0).y));
	Vec position = act->mOwner->GetJointWorldPos("second_null");
	position.y += 0.5f;

	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; i++) {
		XObj* obj = gGame.mXObjs.mObjects[i];
		if (!(obj->mStatus.mFlags & 1) || !(obj->mStatus.mFlags & 0x10000) || (obj->mStatus.mFlags & 0x100000))
			continue;
		if (obj->GetPool() == 7 || obj->GetPool() == 20 || act->mOwner == obj || obj->GetKind() >= 10000)
			continue;
		CVec* objectPos = obj->GetPos();
		f32 dz = objectPos->z - position.z, dx = objectPos->x - position.x;
		if (nw4r::math::FSqrt(dx * dx + dz * dz) > 100.0f + (radius + obj->mFloorXZExtent[0]))
			continue;

		CVec push, contact;
		if ((ProbeObjectFloor(obj, CVec(position.x, position.y, position.z), CVec(position.x, position.y, position.z), radius, halfHeight,
		                      &push, &contact, NULL)
		     & 3)
		    == 3) {
			return;
		}
	}
	if ((rand() & 7) == 0)
		act->mState = 7;
	else
		act->mState = 6;
}

static inline f32 GetHangEdgeOutwardYaw(const XObj* object, const Vec* point, s32 index)
{
	Vec first  = PushEdgePoint(object, index, true, point->y);
	Vec second = PushEdgePoint(object, index, false, point->y);
	CVec outward;
	GetOutwardPerpendicularToEdge((Vec*)point, &first, &second, &outward);
	return WrapAngle(atan2(outward.x, outward.z));
}

static inline Vec GetScaledTargetFloorExtent(const XAction* act)
{
	return *act->mTarget->GetScale() * GetFloorExtent(&act->mTarget->mFloors, act->mTargetFloor);
}

/**
 * @note Address: 0x800FDA78
 * @note Size: 0x20E0
 */
// NONMATCHING: one CVec addition and its aggregate temporaries still differ; the state logic and all other calls are
// reconstructed, including the three static contact objects and their registration calls.
// NONMATCHING: the Wii call list and state transitions match; CVec temporary lifetimes and floating-point scheduling
// around the floor-contact calculations make this build 188 bytes larger
void UpdatePlayerHangAction(XActHang* act, s32 anim, CObj* model, u32 frames, f32 frame, f32 end)
{
	switch (act->mState) {
	case 1: {
		static CVec contact, normal, start;
		if (anim != 0x13) {
			if (act->mTarget != NULL) {
				f32 angle = GetFloorFacingAngle(act->mTarget, act->mOwner->GetPos(), act->mTargetFloor, 1, &contact, &normal);
				if (__fpclassifyf(angle) != FP_NAN) {
					StopPlayerMotion(act->mOwner);
					act->mOwner->SetAnim(0x13, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
					act->mOwner->SetRotationY(angle);
					start     = *act->mOwner->GetPos();
					contact.y = start.y;
				} else {
					act->mState  = 0;
					act->mTarget = NULL;
					return;
				}
			}
			if (CheckStageFlag(gGame.mStage, 1) && act->mOwner->mPlug.mConnection) {
				act->mOwner->mPlug.mConnection = 0;
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(0x14, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mState         = 5;
			act->mMoveDirection = 0;
			if (act->mTarget != NULL) {
				if (act->mTarget->mFloors[act->mTargetFloor].mId == 0) {
					CVec owner(*act->mOwner->GetPos());
					owner.y = 0.0f;
					CVec floor(GetTargetFloorPosition(act));
					floor.y           = 0.0f;
					act->mFloorCenter = floor;
					act->mDistance    = PSVECDistance(&owner, &floor);
				} else {
					act->mOwner->SetPos(contact - normal * 4.0f);
				}
			}
		} else if (act->mTarget != NULL) {
			if (act->mTarget->mFloors[act->mTargetFloor].mId == 0) {
				f32 radius = act->mOwner->GetScale()->x * GetScaledTargetFloorExtent(act).x;
				CVec owner(*act->mOwner->GetPos());
				owner.y = 0.0f;
				CVec floor(GetTargetFloorPosition(act));
				floor.y = 0.0f;
				if (PSVECDistance(&owner, &floor) < 4.0f + radius) {
					f32 yaw = act->mOwner->mMoveRotate.y;
					act->mOwner->SetTranslateX(act->mOwner->GetPos()->x - 0.2f * (f32)sin(yaw));
					act->mOwner->SetTranslateZ(act->mOwner->GetPos()->z - 0.2f * (f32)cos(yaw));
				}
			} else {
				CVec delta = (contact - normal * 4.0f) - start;
				act->mOwner->SetPos((contact - normal * 4.0f) - delta * (1.0f - frame / end));
			}
		}
		break;
	}
	case 4:
		if (anim != 0x7A && anim != 0xCA) {
			if (act->mTarget != NULL) {
				s32 index = FindPlayerSupportingFloor(act->mOwner, 1, act->mTargetFloor);
				if (index >= 0) {
					act->mTargetFloor = index;
				}
				f32 yaw;
				if (act->mTarget->mFloors[act->mTargetFloor].mId == 0) {
					CVec owner(*act->mOwner->GetPos());
					owner.y = 0.0f;
					CVec floor(GetTargetFloorPosition(act));
					floor.y = 0.0f;
					yaw     = PI + (f32)atan2(floor.x - owner.x, floor.z - owner.z);
				} else {
					yaw = PI + GetHangEdgeOutwardYaw(act->mTarget, act->mOwner->GetPos(), act->mTargetFloor);
				}
				yaw                   = WrapAngle(yaw);
				act->mHangStartOffset = *act->mOwner->GetPos() - *act->mTarget->GetPos();
				Vec pos               = *act->mOwner->GetPos();
				pos.x += 1.5f * (f32)sin(PI + yaw);
				pos.z += 1.5f * (f32)cos(PI + yaw);
				act->mOwner->SetPos(pos);
				SyncRopePosition(act->mOwner);
			}
			act->mOwner->SetAnim(0x7A, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			return;
		}
		if (model->IsAnimDone()) {
			act->mOwner->SetPos(*act->mTarget->GetPos() + act->mHangStartOffset);
			SyncRopePosition(act->mOwner);
			act->mState               = 0;
			act->mTarget              = NULL;
			act->mOwner->mJump.mState = 3;
			if (CheckStageFlag(gGame.mStage, 1) && act->mOwner->mPlug.mConnection) {
				act->mOwner->mPlug.mConnection = 0;
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
			}
			return;
		}
		if (!act->mStickAway) {
			return;
		}
		if (act->mOwner->GetAnimFrame() / act->mOwner->GetAnimEndFrame() <= 0.6f) {
			StandAfterLift(act->mOwner);
			act->mState  = 0;
			act->mTarget = NULL;
			return;
		}
		act->mOwner->SetPos(*act->mTarget->GetPos() + act->mHangStartOffset);
		SyncRopePosition(act->mOwner);
		if (act->mOwner->GetAttachment() == 2 || act->mOwner->mLift.mState) {
			act->mOwner->mJump.mState = 2;
			act->mState               = 0;
			act->mTarget              = NULL;
			if (CheckStageFlag(gGame.mStage, 1) && act->mOwner->mPlug.mConnection) {
				act->mOwner->mPlug.mConnection = 0;
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
			}
		} else if (act->mTarget != NULL && (act->mTarget->mStatus.mFlags & 0x800000000ULL)) {
			act->mOwner->mLadder.mState       = 3;
			act->mOwner->mLadder.mTarget      = act->mTarget;
			act->mOwner->mLadder.mTargetFloor = act->mTarget->mSelectedFloorIndex;
			act->mState                       = 0;
			act->mTarget                      = NULL;
		} else if (act->mTarget != NULL && (act->mTarget->mStatus.mFlags & 0x1000000000ULL)) {
			act->mOwner->mRope.mState       = 3;
			act->mOwner->mRope.mTarget      = act->mTarget;
			act->mOwner->mRope.mTargetFloor = act->mTarget->mSelectedFloorIndex;
			act->mState                     = 0;
			act->mTarget                    = NULL;
			return;
		} else {
			act->mState = 3;
			return;
		}
	case 3:
		if (anim != 0x76) {
			if (act->mTarget != NULL) {
				s32 index = FindPlayerSupportingFloor(act->mOwner, 1, act->mTargetFloor);
				if (index >= 0) {
					act->mTargetFloor = index;
				}
				CVec contact(0.0f, 0.0f, 0.0f);
				f32 yaw;
				if (act->mTarget->mFloors[act->mTargetFloor].mId == 0) {
					CVec owner(*act->mOwner->GetPos());
					owner.y = 0.0f;
					CVec floor(GetTargetFloorPosition(act));
					floor.y = 0.0f;
					yaw     = PI + (f32)atan2(floor.x - owner.x, floor.z - owner.z);
				} else {
					yaw = PI + GetFloorFacingAngle(act->mTarget, act->mOwner->GetPos(), act->mTargetFloor, 0, &contact, NULL);
					if (__fpclassifyf(yaw) == FP_NAN) {
						act->mOwner->mJump.mState = 2;
						act->mState               = 0;
						act->mTarget              = NULL;
						return;
					}
				}
				yaw = WrapAngle(yaw);
				act->mOwner->SetRotationY(yaw);
				act->mOwner->SetAnim(0x13, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mOwner->SetAnim(0x13, TRUE, act->mOwner->GetAnimEndFrame(), 1.0f, 1.0f, 15.0f);
				act->mOwner->UpdateAnim(0.0f);
				CVec local = act->mOwner->GetNodeTranslate("second_null");
				CVec delta = act->mOwner->GetWorldPos("second_null") - *act->mOwner->GetPos();
				delta.y    = -delta.y;
				act->mOwner->SetPos(*act->mOwner->GetPos() + delta);
				SyncRopePosition(act->mOwner);
				act->mOwner->SetAnim(0x76, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
				local.x = -local.x;
				local.z = -local.z;
				act->mOwner->GetResNode("second_null").SetTranslate(local.x, local.y, local.z);
				Vec pos = *act->mOwner->GetPos();
				f32 distance;
				if (act->mTarget->mFloors[act->mTargetFloor].mId == 0) {
					CVec owner(*act->mOwner->GetPos());
					owner.y = 0.0f;
					CVec floor(GetTargetFloorPosition(act));
					floor.y  = 0.0f;
					yaw      = PI + (f32)atan2(floor.x - owner.x, floor.z - owner.z);
					distance = 1.0f + (PSVECDistance(&owner, &floor) - act->mOwner->GetScale()->x * GetScaledTargetFloorExtent(act).x);
				} else {
					pos.x    = contact.x;
					pos.z    = contact.z;
					distance = 1.0f;
				}
				yaw = WrapAngle(yaw);
				pos.x += distance * (f32)sin(PI + yaw);
				pos.z += distance * (f32)cos(PI + yaw);
				Vec offset = act->mTargetOffset;
				Mtx rotate;
				PSMTXRotRad(rotate, 'y', yaw);
				PSMTXMultVec(rotate, &offset, &offset);
				pos.x += offset.x;
				pos.z += offset.z;
				act->mOwner->SetPos(pos);
				SyncRopePosition(act->mOwner);
			}
			if (CheckStageFlag(gGame.mStage, 1) && act->mOwner->mPlug.mConnection) {
				act->mOwner->mPlug.mConnection = 0;
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->FindResNode("second_null");
			act->mOwner->SetRotationY(PI + act->mOwner->mMoveRotate.y);
			act->mOwner->SetAnim(0x13, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mOwner->SetAnim(0x13, TRUE, act->mOwner->GetAnimEndFrame(), 1.0f, 1.0f, 15.0f);
			act->mOwner->UpdateAnim(0.0f);
			CVec local = act->mOwner->GetNodeTranslate("second_null");
			act->mOwner->GetWorldPos("second_null") - *act->mOwner->GetPos();
			act->mOwner->GetResNode("second_null").SetTranslate(local.x, local.y, local.z);
			act->mOwner->SetAnim(0x14, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mState         = 5;
			act->mMoveDirection = 0;
			if (act->mTarget != NULL && act->mTarget->mFloors[act->mTargetFloor].mId == 0) {
				CVec owner(*act->mOwner->GetPos());
				owner.y = 0.0f;
				CVec floor(GetTargetFloorPosition(act));
				floor.y           = 0.0f;
				act->mFloorCenter = floor;
				act->mDistance    = PSVECDistance(&owner, &floor);
			}
		}
		break;
	case 2:
		if (anim != 0x18) {
			act->mOwner->SetAnim(0x18, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			if (act->mTarget != NULL) {
				act->mOwner->SetRotationY(GetHangEdgeOutwardYaw(act->mTarget, act->mOwner->GetPos(), act->mTargetFloor));
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			act->mOwner->SetRotationY(PI + act->mOwner->mMoveRotate.y);
			act->mOwner->SetAnim(0x14, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mOwner->UpdateAnim(0.0f);
			act->mOwner->SetPos(*act->mOwner->GetPos() + (*act->mOwner->GetPos() - act->mOwner->GetWorldPos("second_null")));
			SyncRopePosition(act->mOwner);
			act->mState         = 5;
			act->mMoveDirection = 0;
		}
		break;
	case 5:
		if (act->mMoveDirection == -1) {
			if (anim != 0x16) {
				act->mOwner->SetAnim(0x16, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			}
		} else if (act->mMoveDirection == 1) {
			if (anim != 0x15) {
				act->mOwner->SetAnim(0x15, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			}
		} else if (anim != 0x14) {
			act->mOwner->SetAnim(0x14, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
		}
		break;
	case 6:
	case 7: {
		s32 next = act->mState == 7 ? 0x7D : 0x17;
		if (anim != next) {
			act->mOwner->SetAnim(next, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			StandAfterLift(act->mOwner, 1.0f);
			act->mState  = 0;
			act->mTarget = NULL;
		}
		break;
	}
	case 8:
		act->mOwner->SetAnim(0x19, TRUE, 15.0f, 1.0f, 1.0f, 15.0f);
		act->mState = 9;
	case 9:
		if (anim != 0x19) {
			act->mOwner->SetAnim(0x19, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			return;
		}
		if (!model->IsAnimDone()) {
			return;
		}
		act->mOwner->SetAnim(0x1A, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
		act->mState  = 10;
		act->mTarget = NULL;
	case 10:
		if (act->mOwner->GetHeight() <= 0.0f) {
			if (act->mOwner->mFallDistance > 30.0f) {
				act->mState = 0;
				act->mOwner->SetAnim(0x8E, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mOwner->mJump.mState = 5;
				ApplyPlayerJumpStrength(&act->mOwner->mJump, act->mOwner->mFallDistance);
				act->mOwner->SetColor(1, 255, 0, 0, 0.0f);
				act->mOwner->SetColor(1, 0, 0, 0, 0.3f);
				StartScreenFade(&gGame.mScrnTex.mColor, 255, 0, 0, 0, 100, 100, 200, 0, 0.3f);
			} else {
				act->mOwner->SetAnim(0x1B, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mState = 11;
			}
		} else if (act->mOwner->GetAttachment() == 1) {
			act->mState                 = 0;
			act->mOwner->mCopter.mState = 8;
		}
		break;
	case 11:
		if (model->IsAnimDone()) {
			StandAfterLift(act->mOwner, 1.0f);
			act->mState = 0;
		}
		break;
	}
}

/**
 * @note Address: 0x800FFB58
 * @note Size: 0x48
 */
// resets the jump and stops its dust effect
void ResetPlayerJumpAction(XActJump* act)
{
	act->Reset();
	fn_800A12F8(gGame.mEvtPtcl.mEffects, 0x15, TRUE);
}

/**
 * @note Address: 0x800FFBA0
 * @note Size: 0x18
 */
void XActJump::HandleInput(const CPadOne&, f32& moveWeight)
{
	if (mState != 0) {
		moveWeight = 0.0f;
	}
}

static inline void JumpAnim(XActJump* act, s32 id, f32 loop = 1.0f)
{
	act->mOwner->SetAnim(id, FALSE, 0.0f, 1.0f, loop, 15.0f);
}

static inline void EndJump(XActJump* act)
{
	XObjChr* owner = act->mOwner;
	owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	owner->mIdleLoops = 3;
	act->mState       = 0;
}

static inline BOOL AdvanceJumpArc(XActJump* act, u32 frames)
{
	if (act->mArcAngle < HALF_PI) {
		if ((act->mArcAngle += act->mArcStep * frames) > HALF_PI) {
			act->mArcAngle = HALF_PI;
		}
		f32 sine = (f32)sin(act->mArcAngle);
		f32 lift = act->mRise * sine;
		act->mOwner->SetTranslateY(act->mArcPosition.y + lift);
		f32 angle = act->mOwner->mMoveRotate.y;
		f32 dx    = act->mForward * (act->mArcStep * (f32)sin(angle));
		f32 dz    = act->mForward * (act->mArcStep * (f32)cos(angle));
		act->mOwner->SetTranslateX(act->mArcPosition.x += dx);
		act->mOwner->SetTranslateZ(act->mArcPosition.z += dz);
		return FALSE;
	}
	return TRUE;
}

static inline void StartJumpDust(XActJump* act, u32 id, s32 group)
{
	MtxP mtx               = act->mOwner->GetWorldMtx();
	EffectInstance* effect = fn_800A11A4((EffectInstance*)&gGame.mEvtPtcl, id, group);
	if (effect != NULL) {
		effect->mtx = mtx;
		UpdateEffectMtx(effect);
	}
}

/**
 * @note Address: 0x800FFBB8
 * @note Size: 0x199C
 */
// NONMATCHING: action/vector lifetimes use extra saved FPRs and a smaller frame; the proximity check has one fewer inlined FSqrt
void UpdatePlayerJumpAction(XActJump* act, s32 anim, CObj* model, u32 frames, f32 frame, f32 end)
{
	BOOL interrupt = FALSE;
	if (!gGame.mEvt.mData.mScript) {
		CPad pad(0);
		if (GetControlStickMagnitude(pad.mPad) > 0.0f) {
			switch (act->mState) {
			case 19:
				if (frame > 1.0f) {
					interrupt = TRUE;
				}
				break;
			case 4:
			case 18:
				if (frame > 3.0f) {
					interrupt = TRUE;
				}
				break;
			case 10:
			case 13:
			case 16:
				if (end == 0.0f) {
					act->mOwner->SetAnimRate(1.0f + 2.0f * (0.0f * GetControlStickMagnitude(pad.mPad)));
				} else {
					act->mOwner->SetAnimRate(1.0f + 2.0f * ((frame / end) * GetControlStickMagnitude(pad.mPad)));
				}
				break;
			}
		}
	}
	s32 next     = -1;
	BOOL playing = FALSE;
	switch (act->mState) {
	case 1:
		if (anim != 0x1C) {
			JumpAnim(act, 0x1C, 0.0f);
			return;
		}
		if (!model->IsAnimDone()) {
			return;
		}
		act->mState = 2;
	case 2:
	case 3:
	case 17:
		if (act->mOwner->GetHeight() <= 0.0f || (act->mOwner->GetHeight() <= 1.0f && GetPlayerFloorSlope(act->mOwner).Length() > 0.5f)) {
			if (act->mOwner->mLift.mState == 20) {
				act->mState = 0;
				return;
			}
			if (act->mOwner->mFallDistance > 30.0f) {
				JumpAnim(act, 0x8E);
				act->mState = 5;
				ApplyPlayerJumpStrength(act, act->mOwner->mFallDistance);
				act->mOwner->SetColor(1, 255, 0, 0, 0.0f);
				act->mOwner->SetColor(1, 0, 0, 0, 0.3f);
				StartScreenFade(&gGame.mScrnTex.mColor, 255, 0, 0, 0, 100, 100, 200, 0, 0.3f);
			} else if (act->mOwner->mFallDistance > 11.5f) {
				JumpAnim(act, 0x1E);
				act->mState = 4;
				if (act->mOwner->mFallDistance > 12.5f) {
					StartJumpDust(act, 6, 1);
				}
			} else if (act->mOwner->mFallDistance > 7.5f) {
				JumpAnim(act, 0x1F);
				act->mState = 18;
			} else {
				JumpAnim(act, 0x20);
				act->mState = 19;
			}
		} else if (act->mOwner->mLift.mState != 20) {
			if (act->mState == 3) {
				next    = 0x7C;
				playing = anim == 0x7C;
			} else {
				next    = 0x1D;
				playing = anim == 0x1D || anim == 0x93;
			}
			if (!playing) {
				JumpAnim(act, next, 0.0f);
			}
		}
		break;
	case 4:
		if (act->mOwner->mLift.mState == 20) {
			act->mState = 0;
			return;
		}
		if (model->IsAnimDone() || interrupt) {
			EndJump(act);
		}
		break;
	case 5:
		if (act->mOwner->mLift.mState == 20) {
			act->mState = 0;
			return;
		}
		if (model->IsAnimDone()) {
			JumpAnim(act, 0x8F);
			act->mState = 6;
			StartJumpDust(act, 0x15, 1);
			PlayWiiSoundEffect(&gGame.mSound, 0x87, 1.0f, 0.0f);
			PlayWiiSoundEffect(&gGame.mSound, 0xA3, 1.0f, 0.0f);
		}
		break;
	case 6:
		if (act->mOwner->mLift.mState == 20) {
			act->mState = 0;
			return;
		}
		if ((act->mStrength -= frames) <= 0.0f) {
			s32 id;
			if (act->mTargetStrength >= 50.0f) {
				id = 0x9A;
			} else {
				id = 0x90;
				if (act->mTargetStrength >= 45.0f && !gGame.mEvt.mData.mScript) {
					XObjChr* chr = act->mOwner;
					if (chr->mLift.mState && IsCarryingTool(chr->mLift, 22)) {
						PutAwayLiftedObject(&chr->mLift);
					}
				}
			}
			JumpAnim(act, id);
			act->mState = 7;
			fn_800A12F8(gGame.mEvtPtcl.mEffects, 0x15, FALSE);
			StopWiiSfx(&gGame.mSound, 0xA3, 0.0f);
		} else if (!IsWiiSfxPlaying(&gGame.mSound, 0xA3)) {
			PlayWiiSoundEffect(&gGame.mSound, 0xA3, 1.0f, 0.0f);
		}
		break;
	case 7:
		if (act->mOwner->mLift.mState == 20) {
			act->mState = 0;
			return;
		}
		if (model->GetAnimId() == 0x147) {
			act->mState = 0;
			return;
		}
		if (model->IsAnimDone()) {
			EndJump(act);
		}
		break;
	case 8:
		if (next < 0) {
			next    = 0x5A;
			playing = anim == next || anim == 0x10F || anim == 0x115;
		}
	case 11:
		if (next < 0) {
			next    = 0x60;
			playing = anim == next || anim == 0x112 || anim == 0x118;
		}
	case 14:
		if (next < 0) {
			next    = 0x63;
			playing = anim == next || anim == 0x11B || anim == 0x11E;
		}
		if (!playing) {
			act->mTargetHeight = act->mTarget->mSelectedFloorHeight;
			const Vec* pos     = act->mOwner->GetPos();
			if (pos->y >= act->mTargetHeight) {
				act->mState = 0;
				return;
			}
			if (act->mTarget) {
				f32 yaw = GetFloorFacingAngle(act->mTarget, pos, act->mTargetFloor, 0, NULL, NULL);
				if (__fpclassifyf(yaw) != FP_NAN) {
					StopPlayerMotion(act->mOwner);
					JumpAnim(act, next);
					act->mOwner->SetRotationY(yaw);
				} else {
					act->mState  = 0;
					act->mTarget = NULL;
				}
			}
		} else if (model->IsAnimDone()) {
			s32 id = -1;
			switch (act->mState) {
			case 8:
				if (id < 0) {
					id = 0x5B;
				}
				break;
			case 11:
				if (id < 0) {
					id = 0x61;
				}
				break;
			case 14:
				if (id < 0) {
					id = 0x64;
				}
				break;
			}
			JumpAnim(act, id);
			++act->mState;
			if (CheckStageFlag(gGame.mStage, 1)) {
				XObjPlug* plug = &act->mOwner->mPlug;
				if (plug->mConnection) {
					plug->mConnection = 0;
					PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
				}
			}
			if (act->mTarget) {
				act->mArcPosition = *act->mOwner->GetPos();
				act->mRise        = act->mTargetHeight - act->mOwner->GetPos()->y;
				act->mArcAngle    = 0.0f;
				if (act->mRise > 6.0f) {
					act->mArcStep = 0.8f * (HALF_PI / act->mRise);
				} else {
					act->mArcStep = DEG2RAD * 12.0f;
				}
				act->mForward = 5.0f;
				f32 radius    = act->mOwner->GetScale()->x * GetFloorExtent(&act->mOwner->mFloors, 0).x;
				f32 height    = 0.5f
				           * (act->mOwner->GetScale()->x
				              * (GetFloorCenterOffset(&act->mOwner->mFloors, 0).y + GetFloorExtent(&act->mOwner->mFloors, 0).y));
				Mtx rot;
				PSMTXRotRad(rot, 'y', act->mOwner->mMoveRotate.y);
				Vec offset = *act->mOwner->GetScale() * GetFloorCenterOffset(&act->mOwner->mFloors, 0);
				PSMTXMultVec(rot, &offset, &offset);
				f32 yaw = act->mOwner->mMoveRotate.y;
				f32 x   = 3.0f * (f32)sin(yaw) + (offset.x + act->mOwner->GetPos()->x);
				f32 z   = 3.0f * (f32)cos(yaw) + (offset.z + act->mOwner->GetPos()->z);
				f32 y   = 0.5f + act->mTargetHeight;
				for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
					XObj* obj = gGame.mXObjs.mObjects[i];
					if (!(obj->mStatus.mFlags & 1) || !(obj->mStatus.mFlags & 0x10000) || (obj->mStatus.mFlags & 0x100000)) {
						continue;
					}
					if (obj->GetCategory() == 7 || obj->GetCategory() == 20 || act->mOwner == obj || obj->GetKind() >= 10000) {
						continue;
					}
					f32 dx = obj->GetPos()->x - x;
					f32 dz = obj->GetPos()->z - z;
					if (nw4r::math::FSqrt(dx * dx + dz * dz) > 100.0f + (radius + obj->mFloorXZExtent[0])) {
						continue;
					}
					CVec push, contact;
					u32 touch = ProbeObjectFloor(obj, CVec(x, y, z), CVec(x, y, z), radius, height, &push, &contact, NULL) & 3;
					if (touch == 3) {
						act->mForward = 0.0f;
						act->mRise    = 0.8f * act->mRise;
						break;
					}
				}
				AdvanceJumpArc(act, frames);
			}
			if (!act->mTarget || act->mRise <= 0.0f) {
				EndJump(act);
				act->mTarget = NULL;
			}
		}
		break;
	case 9:
		if (next < 0) {
			next    = 0x5B;
			playing = anim == next || anim == 0x110 || anim == 0x116;
		}
	case 12:
		if (next < 0) {
			next    = 0x61;
			playing = anim == next || anim == 0x113 || anim == 0x119;
		}
	case 15:
		if (next < 0) {
			next    = 0x64;
			playing = anim == next || anim == 0x11C || anim == 0x11F;
		}
		if (!playing) {
			JumpAnim(act, next);
		}
		if (AdvanceJumpArc(act, frames)) {
			if (act->mForward == 0.0f) {
				JumpAnim(act, 0x1D, 0.0f);
				act->mState = 17;
				return;
			}
			s32 id = -1;
			switch (act->mState) {
			case 9:
				if (id < 0) {
					id = 0x5C;
				}
			case 12:
				if (id < 0) {
					id = 0x62;
				}
			case 15:
				if (id < 0) {
					id = 0x65;
				}
			}
			JumpAnim(act, id);
			++act->mState;
		}
		break;
	case 10:
		if (next < 0) {
			next    = 0x5C;
			playing = anim == next || anim == 0x111 || anim == 0x117;
		}
	case 13:
		if (next < 0) {
			next    = 0x62;
			playing = anim == next || anim == 0x114 || anim == 0x11A;
		}
	case 16:
		if (next < 0) {
			next    = 0x65;
			playing = anim == next || anim == 0x11D || anim == 0x120;
		}
		if (!playing) {
			JumpAnim(act, next);
			return;
		}
		if (model->IsAnimDone()) {
			EndJump(act);
			act->mTarget = NULL;
		} else if (interrupt) {
			act->mOwner->SetAnimRate(4.0f);
		}
		break;
	case 18:
		if (model->IsAnimDone() || interrupt) {
			EndJump(act);
		}
		break;
	case 19:
		if (model->IsAnimDone() || interrupt) {
			EndJump(act);
		}
		break;
	}
}

/**
 * @note Address: 0x80101554
 * @note Size: 0x2C
 */
CVec GetPlayerFloorSlope(XObjChr* chr)
{
	return chr->mFloorSlope;
}

/**
 * @note Address: 0x80101580
 * @note Size: 0x15C
 */
void XActLadder::HandleInput(const CPadOne&, f32& moveWeight)
{
	mBPressed = FALSE;
	if (mState == 5) {
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL && gWiiPointer.Check(2)) {
			mBPressed = TRUE;
		}
	} else if (mState != 0) {
		moveWeight = 0.0f;
	}
}

/**
 * @note Address: 0x801016DC
 * @note Size: 0x229C
 */
// NONMATCHING: the calls, virtual ones included, follow retail's except that state 5 reads the end frame before the
// frame; aggregate return homes and register/schedule allocation still differ.
void UpdateLadderActionAnimation(XActLadder* act, s32 anim, CObj* model, u32 frames, f32 frame, f32 end)
{
	switch (act->mState) {
	case 1:
		if (anim != 0x66) {
			act->mOwner->SetAnim(0x66, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			if (act->mTarget != NULL) {
				act->mOwner->SetRotationY(WrapAngle(PI + act->mTarget->mMoveRotate.y));
				CVec chrPos(*act->mOwner->GetPos());
				chrPos.y = 0.0f;
				CVec ladPos(*act->mTarget->GetPos());
				ladPos.y = 0.0f;
				CVec off(0.0f, 0.0f, 4.0f);
				Mtx matrix;
				PSMTXRotRad(matrix, 'y', act->mTarget->mMoveRotate.y);
				PSMTXMultVec(matrix, &off, &off);
				ladPos += off;
				act->mPos   = ladPos;
				act->mDist  = PSVECDistance(&ladPos, &chrPos);
				act->mAngle = atan2(chrPos.x - ladPos.x, chrPos.z - ladPos.z);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			act->mOwner->SetAnim(0x67, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mState = 5;
		} else {
			if (act->mTarget != NULL) {
				Vec move = *act->mTarget->GetPos() - act->mTarget->mLastPos;
				act->mPos.x += move.x;
				act->mPos.z += move.z;
				if (act->mDist > 0.0f) {
					if ((act->mDist -= 0.2f * frames) < 0.0f) {
						act->mDist = 0.0f;
					}
					act->mOwner->SetTranslateX(act->mDist * (f32)sin(act->mAngle) + act->mPos.x);
					act->mOwner->SetTranslateZ(act->mDist * (f32)cos(act->mAngle) + act->mPos.z);
				} else {
					act->mOwner->SetTranslateX(act->mPos.x);
					act->mOwner->SetTranslateZ(act->mPos.z);
				}
			}
			if (CheckStageFlag(gGame.mStage, 1) && act->mOwner->mPlug.mConnection && frame >= 25.0f) {
				act->mOwner->mPlug.mConnection = 0;
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
			}
		}
		break;
	case 2:
		if (anim != 0x6D) {
			act->mOwner->SetAnim(0x6D, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			if (act->mTarget != NULL) {
				act->mOwner->SetRotationY(WrapAngle(act->mTarget->mMoveRotate.y));
				CVec chrPos(*act->mOwner->GetPos());
				chrPos.y = 0.0f;
				CVec ladPos(*act->mTarget->GetPos());
				ladPos.y = 0.0f;
				CVec off(0.0f, 0.0f, -1.5f);
				Mtx matrix;
				PSMTXRotRad(matrix, 'y', act->mTarget->mMoveRotate.y);
				PSMTXMultVec(matrix, &off, &off);
				ladPos += off;
				act->mPos   = ladPos;
				act->mDist  = PSVECDistance(&ladPos, &chrPos);
				act->mAngle = atan2(chrPos.x - ladPos.x, chrPos.z - ladPos.z);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			act->mOwner->SetRotationY(PI + act->mOwner->mMoveRotate.y);
			act->mOwner->SetAnim(0x68, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mState = 5;
		} else {
			if (act->mTarget != NULL) {
				Vec move = *act->mTarget->GetPos() - act->mTarget->mLastPos;
				act->mPos.x += move.x;
				act->mPos.z += move.z;
				if (act->mDist > 0.0f && frame > 20.0f) {
					if ((act->mDist -= 0.2f * frames) < 0.0f) {
						act->mDist = 0.0f;
					}
					act->mOwner->SetTranslateX(act->mDist * (f32)sin(act->mAngle) + act->mPos.x);
					act->mOwner->SetTranslateZ(act->mDist * (f32)cos(act->mAngle) + act->mPos.z);
				}
			}
			if (CheckStageFlag(gGame.mStage, 1) && act->mOwner->mPlug.mConnection && frame >= 50.0f) {
				act->mOwner->mPlug.mConnection = 0;
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
			}
		}
		break;
	case 3:
		if (anim != 0x87) {
			if (act->mTarget != NULL) {
				if (act->mTarget->mFloors[act->mTargetFloor].mId == 0) {
					CVec chrPos(*act->mOwner->GetPos());
					chrPos.y = 0.0f;
					CVec point(GetTargetFloorPosition(act));
					point.y = 0.0f;
					act->mOwner->SetRotationY(PI + (f32)atan2(point.x - chrPos.x, point.z - chrPos.z));
				} else {
					act->mOwner->SetRotationY(act->mTarget->mMoveRotate.y);
				}
				act->mOwner->SetAnim(0x87, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mOwner->SetAnim(0x87, TRUE, act->mOwner->GetAnimEndFrame(), 1.0f, 1.0f, 15.0f);
				act->mOwner->UpdateAnim(0.0f);
				CVec delta = act->mOwner->GetJointWorldPos("second_null") - *act->mOwner->GetPos();
				act->mOwner->SetTranslateX(act->mOwner->GetPos()->x - delta.x);
				act->mOwner->SetTranslateZ(act->mOwner->GetPos()->z - delta.z);
				act->mOwner->SetTranslateY(act->mTarget->mMaxFloorHeight);
				act->mOwner->SetAnim(0x87, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				CVec chrPos(*act->mOwner->GetPos());
				chrPos.y = 0.0f;
				CVec ladPos(*act->mTarget->GetPos());
				ladPos.y = 0.0f;
				CVec off(0.0f, 0.0f, -1.0f);
				Mtx matrix;
				PSMTXRotRad(matrix, 'y', act->mTarget->mMoveRotate.y);
				PSMTXMultVec(matrix, &off, &off);
				ladPos += off;
				act->mPos   = ladPos;
				act->mDist  = PSVECDistance(&ladPos, &chrPos);
				act->mAngle = atan2(chrPos.x - ladPos.x, chrPos.z - ladPos.z);
			}
			if (CheckStageFlag(gGame.mStage, 1) && act->mOwner->mPlug.mConnection) {
				act->mOwner->mPlug.mConnection = 0;
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->FindResNode("second_null");
			act->mOwner->SetRotationY(PI + act->mOwner->mMoveRotate.y);
			CVec delta = act->mOwner->GetWorldPos("second_null") - *act->mOwner->GetPos();
			delta.x    = -delta.x;
			delta.z    = -delta.z;
			act->mOwner->SetPos(*act->mOwner->GetPos() + delta);
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			act->mOwner->SetAnim(0x68, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mState         = 5;
			act->mMoveDirection = 0;
		} else if (act->mTarget != NULL) {
			Vec move = *act->mTarget->GetPos() - act->mTarget->mLastPos;
			act->mPos.x += move.x;
			act->mPos.z += move.z;
			if (act->mDist > 0.0f) {
				if ((act->mDist -= 0.4f * frames) < 0.0f) {
					act->mDist = 0.0f;
				}
				act->mOwner->SetTranslateX(act->mDist * (f32)sin(act->mAngle) + act->mPos.x);
				act->mOwner->SetTranslateZ(act->mDist * (f32)cos(act->mAngle) + act->mPos.z);
			} else {
				act->mOwner->SetTranslateX(act->mPos.x);
				act->mOwner->SetTranslateZ(act->mPos.z);
			}
			act->mOwner->SetTranslateY(act->mTarget->mMaxFloorHeight);
		}
		break;
	case 4:
		act->mOwner->SetAnim(0x68, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
		act->mState = 5;
		break;
	case 5:
		if (anim == 0x69 || anim == 0x6A || anim == 0x6B || anim == 0x6C) {
			if (model->GetAnimFrame() >= model->GetAnimEndFrame()) {
				CVec hand = act->mOwner->GetNodeTranslate("second_null");
				if (hand.y < 0.0f) {
					hand.y = (s32)(hand.y - 0.5f);
				}
				act->mOwner->GetResNode("second_null").SetTranslate(hand.x, hand.y, hand.z);
				act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
				SyncRopePosition(act->mOwner);
				act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
				if (act->mMoveDirection == 1) {
					if (act->mTarget != NULL && 14.0f + act->mOwner->GetJointWorldPos("second_null").y >= act->mTarget->mFloorHeights[0]) {
						act->mState = 6;
						if (anim == 0x69 || anim == 0x6B) {
							act->mOwner->SetAnim(0x6F, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
						} else if (anim == 0x6A || anim == 0x6C) {
							act->mOwner->SetAnim(0x6E, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
						}
					} else if (anim == 0x69 || anim == 0x6B) {
						act->mOwner->SetAnim(0x6A, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
					} else if (anim == 0x6A || anim == 0x6C) {
						act->mOwner->SetAnim(0x69, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
					}
				} else if (act->mMoveDirection == -1) {
					if (act->mOwner->GetHeight() <= 2.0f) {
						act->mState = 7;
						if (anim == 0x69 || anim == 0x6B) {
							act->mOwner->SetAnim(0x71, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
						} else if (anim == 0x6A || anim == 0x6C) {
							act->mOwner->SetAnim(0x70, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
						}
					} else if (anim == 0x69 || anim == 0x6B) {
						act->mOwner->SetAnim(0x6C, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
					} else if (anim == 0x6A || anim == 0x6C) {
						act->mOwner->SetAnim(0x6B, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
					}
				} else if (anim == 0x69 || anim == 0x6B) {
					act->mOwner->SetAnim(0x68, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				} else if (anim == 0x6A || anim == 0x6C) {
					act->mOwner->SetAnim(0x67, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				}
				if (act->mBPressed && act->mState == 5) {
					act->mState = 9;
				}
			}
		} else {
			if (act->mMoveDirection == 1) {
				if (act->mTarget != NULL && 14.0f + act->mOwner->GetJointWorldPos("second_null").y >= act->mTarget->mFloorHeights[0]) {
					act->mState = 6;
					if (anim == 0x67) {
						act->mOwner->SetAnim(0x6E, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
					} else if (anim == 0x68) {
						act->mOwner->SetAnim(0x6F, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
					}
				} else if (anim == 0x67) {
					act->mOwner->SetAnim(0x69, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				} else if (anim == 0x68) {
					act->mOwner->SetAnim(0x6A, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				}
			} else if (act->mMoveDirection == -1) {
				if (act->mOwner->GetHeight() <= 2.0f) {
					act->mState = 7;
					if (anim == 0x67) {
						act->mOwner->SetAnim(0x70, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
					} else if (anim == 0x68) {
						act->mOwner->SetAnim(0x71, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
					}
				} else if (anim == 0x67) {
					act->mOwner->SetAnim(0x6B, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				} else if (anim == 0x68) {
					act->mOwner->SetAnim(0x6C, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				}
			}
			if (act->mBPressed && act->mState == 5) {
				act->mState = 9;
			}
		}
		break;
	case 6:
		if (anim != 0x6E && anim != 0x6F) {
			if (anim == 0x69 || anim == 0x6B) {
				act->mOwner->SetAnim(0x6F, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x6A || anim == 0x6C) {
				act->mOwner->SetAnim(0x6E, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x67) {
				act->mOwner->SetAnim(0x6E, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x68) {
				act->mOwner->SetAnim(0x6F, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			StandAfterLift(act->mOwner, 1.0f);
			act->mState  = 0;
			act->mTarget = NULL;
		}
		break;
	case 7:
		if (anim != 0x70 && anim != 0x71) {
			if (anim == 0x69 || anim == 0x6B) {
				act->mOwner->SetAnim(0x71, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x6A || anim == 0x6C) {
				act->mOwner->SetAnim(0x70, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x67) {
				act->mOwner->SetAnim(0x70, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x68) {
				act->mOwner->SetAnim(0x71, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			StandAfterLift(act->mOwner, 1.0f);
			act->mState  = 0;
			act->mTarget = NULL;
		}
		break;
	case 8:
		if (anim == 0x69 || anim == 0x6B) {
			act->mOwner->SetAnim(0x73, TRUE, 10.0f, 1.0f, 1.0f, 15.0f);
		} else if (anim == 0x6A || anim == 0x6C) {
			act->mOwner->SetAnim(0x72, TRUE, 10.0f, 1.0f, 1.0f, 15.0f);
		} else if (anim == 0x67) {
			act->mOwner->SetAnim(0x72, TRUE, 10.0f, 1.0f, 1.0f, 15.0f);
		} else if (anim == 0x68) {
			act->mOwner->SetAnim(0x73, TRUE, 10.0f, 1.0f, 1.0f, 15.0f);
		}
		act->mState = 9;
	case 9:
		if (anim != 0x72 && anim != 0x73) {
			if (anim == 0x69 || anim == 0x6B) {
				act->mOwner->SetAnim(0x73, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x6A || anim == 0x6C) {
				act->mOwner->SetAnim(0x72, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x67) {
				act->mOwner->SetAnim(0x72, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			} else if (anim == 0x68) {
				act->mOwner->SetAnim(0x73, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			if (act->mOwner->GetAttachment() == 1) {
				act->mState                 = 0;
				act->mOwner->mCopter.mState = 4;
			} else {
				act->mOwner->SetAnim(0x74, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mState = 10;
			}
			act->mTarget = NULL;
		}
		break;
	case 10:
		if (act->mOwner->GetHeight() <= 0.0f) {
			if (act->mOwner->mFallDistance > 30.0f) {
				act->mState = 0;
				act->mOwner->SetAnim(0x8E, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mOwner->mJump.mState = 5;
				ApplyPlayerJumpStrength(&act->mOwner->mJump, act->mOwner->mFallDistance);
				act->mOwner->SetColor(1, 255, 0, 0, 0.0f);
				act->mOwner->SetColor(1, 0, 0, 0, 0.3f);
				StartScreenFade(&gGame.mScrnTex.mColor, 255, 0, 0, 0, 100, 100, 200, 0, 0.3f);
			} else {
				act->mOwner->SetAnim(0x75, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
				act->mState = 11;
			}
		}
		break;
	case 11:
		if (model->IsAnimDone()) {
			StandAfterLift(act->mOwner);
			act->mState = 0;
		}
		break;
	}
}

/**
 * @note Address: 0x80103978
 * @note Size: 0x1A4
 */
void XActRope::HandleInput(const CPadOne&, f32& moveWeight)
{
	if (mState == 5) {
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL) {
			// b lets go of the rope
			if (gWiiPointer.Check(2)) {
				mState = 8;
			}
			if (mOwner->GetAnimId() == 0x8A || mOwner->GetAnimId() == 0x8C) {
				moveWeight = 0.0f;
			}
		}
	} else if (mState != 0) {
		moveWeight = 0.0f;
	}
}

/**
 * @note Address: 0x80103B1C
 * @note Size: 0x1C34
 */
// NONMATCHING: the calls match, except that in PositionPlayerAroundRopeTarget ours calls GetPos before sin/cos and retail
// after them; CVec return homes and vector temporaries leave a 0x20 smaller frame and different schedules
void UpdatePlayerRopeAction(XActRope* act, s32 anim, CObj* model, u32 frames, f32 frame, f32 end)
{
	switch (act->mState) {
	case 1:
		if (anim != 0x21) {
			RopeAnim(act, 0x21, 0);
			if (act->mTarget) {
				CVec* target = act->mTarget->GetPos();
				CVec* owner  = act->mOwner->GetPos();
				act->mOwner->SetRotationY(WrapAngle(atan2(target->x - owner->x, target->z - owner->z)));
				CVec player(*act->mOwner->GetPos());
				player.y = 0;
				CVec rope(*act->mTarget->GetPos());
				rope.y = 0;
				CVec offset(act->mTargetOffset);
				offset.y = 0;
				Mtx matrix;
				PSMTXRotRad(matrix, 'y', act->mOwner->mMoveRotate.y);
				PSMTXMultVec(matrix, &offset, &offset);
				rope -= offset;
				act->mPos   = rope;
				act->mDist  = PSVECDistance(&rope, &player);
				act->mAngle = atan2(player.x - rope.x, player.z - rope.z);
			}
		} else if (model->IsAnimDone()) {
			RopeAnim(act, 0x8C, 0);
			act->mState = 5;
		} else {
			if (act->mTarget) {
				Vec delta = *act->mTarget->GetPos() - act->mTarget->mLastPos;
				act->mPos.x += delta.x;
				act->mPos.z += delta.z;
				if (act->mDist > 0 && frame > 20) {
					if ((act->mDist -= .2f * frames) < 0)
						act->mDist = 0;
					act->mOwner->SetTranslateX(act->mDist * (f32)sin(act->mAngle) + act->mPos.x);
					act->mOwner->SetTranslateZ(act->mDist * (f32)cos(act->mAngle) + act->mPos.z);
				} else {
					act->mOwner->SetTranslateX(act->mPos.x);
					act->mOwner->SetTranslateZ(act->mPos.z);
				}
			}
			ReleaseRopePlug(act, frame, 28);
		}
		break;
	case 2:
		if (anim != 0x98) {
			RopeAnim(act, 0x98, 0);
			if (act->mTarget) {
				act->mOwner->SetRotationY(WrapAngle(act->mTarget->mMoveRotate.y));
				CVec player(*act->mOwner->GetPos());
				player.y = 0;
				CVec rope(*act->mTarget->GetPos());
				rope.y = 0;
				CVec offset;
				offset.Set(0.0f, 0.0f, -.5f);
				Mtx matrix;
				PSMTXRotRad(matrix, 'y', act->mTarget->mMoveRotate.y);
				PSMTXMultVec(matrix, &offset, &offset);
				rope += offset;
				act->mPos   = rope;
				act->mDist  = PSVECDistance(&rope, &player);
				act->mAngle = atan2(player.x - rope.x, player.z - rope.z);
			}
		} else if (model->IsAnimDone()) {
			CVec pos   = act->mOwner->GetJointWorldPos("second_null");
			Vec offset = act->mTargetOffset;
			Mtx matrix;
			PSMTXRotRad(matrix, 'y', act->mTarget->mMoveRotate.y);
			PSMTXMultVec(matrix, &offset, &offset);
			act->mOwner->SetPos(pos.x + offset.x, pos.y - offset.y, pos.z + offset.z);
			SyncRopePosition(act->mOwner);
			act->mOwner->SetRotationY(PI + act->mOwner->mMoveRotate.y);
			act->mOwner->GetResNode("second_null").SetTranslate(act->mTargetOffset.x, act->mTargetOffset.y, act->mTargetOffset.z);
			RopeAnim(act, 0x8C, 1);
			act->mState = 5;
		} else {
			if (act->mTarget) {
				CVec delta = *act->mTarget->GetPos() - act->mTarget->mLastPos;
				act->mPos.x += delta.x;
				act->mPos.z += delta.z;
				if (act->mDist > 0 && frame > 80) {
					if ((act->mDist -= .2f * frames) < 0)
						act->mDist = 0;
					act->mOwner->SetTranslateX(act->mDist * (f32)sin(act->mAngle) + act->mPos.x);
					act->mOwner->SetTranslateZ(act->mDist * (f32)cos(act->mAngle) + act->mPos.z);
				}
			}
			ReleaseRopePlug(act, frame, 80);
		}
		break;
	case 3:
		if (anim != 0x85) {
			if (act->mTarget) {
				act->mOwner->SetRotationY(act->mTarget->mMoveRotate.y);
				RopeAnim(act, 0x8A, 1, TRUE);
				act->mOwner->UpdateAnim(0);
				act->mOwner->GetNodeTranslate("second_null");
				CVec delta = act->mOwner->GetWorldPos("second_null") - *act->mOwner->GetPos();
				delta.y    = -delta.y;
				act->mOwner->SetTranslateY(delta.y + act->mOwner->GetPos()->y);
				RopeAnim(act, 0x85, 1);
				CVec player(*act->mOwner->GetPos());
				player.y = 0;
				CVec rope(*act->mTarget->GetPos());
				rope.y = 0;
				CVec offset;
				offset.Set(0.0f, 0.0f, -.5f);
				Mtx matrix;
				PSMTXRotRad(matrix, 'y', act->mTarget->mMoveRotate.y);
				PSMTXMultVec(matrix, &offset, &offset);
				rope += offset;
				act->mPos   = rope;
				act->mDist  = PSVECDistance(&rope, &player);
				act->mAngle = atan2(player.x - rope.x, player.z - rope.z);
			}
			ReleaseRopePlug(act, 0, 0);
		} else if (model->IsAnimDone()) {
			act->mOwner->FindResNode("second_null");
			act->mOwner->SetRotationY(PI + act->mOwner->mMoveRotate.y);
			CVec delta = act->mOwner->GetJointWorldPos("second_null") - *act->mOwner->GetPos();
			delta.y    = 0;
			CVec offset(act->mTargetOffset);
			Mtx matrix;
			PSMTXRotRad(matrix, 'y', act->mOwner->mMoveRotate.y);
			PSMTXMultVec(matrix, &offset, &offset);
			offset.y = 0;
			act->mOwner->SetPos(*act->mOwner->GetPos() - (delta + offset));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(act->mTargetOffset.x, act->mTargetOffset.y, act->mTargetOffset.z);
			RopeAnim(act, 0x8C, 1);
			act->mState = 5;
		} else if (act->mTarget) {
			Vec delta = *act->mTarget->GetPos() - act->mTarget->mLastPos;
			act->mPos.x += delta.x;
			act->mPos.z += delta.z;
			if (act->mDist > 0) {
				if ((act->mDist -= .4f * frames) < 0)
					act->mDist = 0;
				act->mOwner->SetTranslateX(act->mDist * (f32)sin(act->mAngle) + act->mPos.x);
				act->mOwner->SetTranslateZ(act->mDist * (f32)cos(act->mAngle) + act->mPos.z);
			} else {
				act->mOwner->SetTranslateX(act->mPos.x);
				act->mOwner->SetTranslateZ(act->mPos.z);
			}
		}
		break;
	case 4:
		RopeAnim(act, 0x8C, 1);
		act->mState = 5;
		break;
	case 5:
		if (anim == 0x8B) {
			if (model->IsAnimDone()) {
				if (act->mMoveDirection == 1)
					RopeAnim(act, 0x8D, 1);
				else
					RopeAnim(act, 0x8C, 1);
			}
		} else if (anim == 0x8D) {
			if (model->IsAnimDone()) {
				if (act->mMoveDirection == 1)
					RopeAnim(act, 0x8B, 1);
				else
					RopeAnim(act, 0x8A, 1);
			}
		} else if (act->mMoveDirection == 1 || act->mMoveDirection == 2) {
			if (anim == 0x8A)
				RopeAnim(act, 0x8B, 1);
			else if (anim == 0x8C)
				RopeAnim(act, 0x8D, 1);
			else if (anim == 0x23)
				RopeAnim(act, 0x8C, 0);
		} else if (act->mMoveDirection == -1) {
			if (act->mOwner->GetHeight() > 0) {
				if (anim != 0x23)
					RopeAnim(act, 0x23, 0);
			} else {
				act->mState = 8;
				RopeAnim(act, 0x25, 0);
			}
		} else if (anim == 0x23)
			RopeAnim(act, 0x8C, 0);
		if (act->mMoveDirection == 1 || act->mMoveDirection == 2) {
			if (act->mTarget && act->mOwner->GetJointWorldPos("carry_obj_nll").y >= act->mTarget->mFloorHeights[0]) {
				act->mOwner->SetTranslateY(act->mTarget->mFloorHeights[0] - act->mTargetOffset.y);
				RopeAnim(act, 0x24, 0);
				act->mState = 6;
				break;
			}
			PlayWiiSoundEffect(&gGame.mSound, 0x7E, 1.0f, 0.0f);
		} else if (act->mMoveDirection == -1)
			PlayWiiSoundEffect(&gGame.mSound, 0x82, 1.0f, 0.0f);
		if (act->mTarget) {
			f32 target = WrapAngle(PI + act->mTarget->mMoveRotate.y);
			f32 angle  = act->mOwner->mMoveRotate.y;
			if (WrapAngle(target - angle) >= PI) {
				angle -= DEG2RAD * 2.f * frames;
				if (WrapAngle(target - angle) < PI)
					angle = target;
			} else {
				angle += DEG2RAD * 2.f * frames;
				if (WrapAngle(target - angle) > PI)
					angle = target;
			}
			if (anim == 0x34 || anim == 0x8B || anim == 0x8D || anim == 0x23)
				act->mOwner->SetRotationY(angle);
			PositionPlayerAroundRopeTarget(act, angle);
		}
		break;
	case 6:
		if (anim != 0x24)
			RopeAnim(act, 0x24, 0);
		else if (model->IsAnimDone()) {
			act->mOwner->SetPos(act->mOwner->GetJointWorldPos("second_null"));
			SyncRopePosition(act->mOwner);
			act->mOwner->GetResNode("second_null").SetTranslate(0.0f, 0.0f, 0.0f);
			XObjChr* owner = act->mOwner;
			owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			owner->mIdleLoops = 3;
			act->mState       = 0;
			act->mTarget      = NULL;
		}
		break;
	case 7:
		RopeAnim(act, 0x25, 1, TRUE, 20);
		act->mState = 8;
	case 8:
		if (anim != 0x25)
			RopeAnim(act, 0x25, 0);
		else if (model->IsAnimDone()) {
			if (act->mOwner->GetAttachment() == 1) {
				act->mState                 = 0;
				act->mOwner->mCopter.mState = 7;
			} else {
				RopeAnim(act, 0x38, 0);
				act->mState = 9;
			}
			act->mTarget = NULL;
		}
		break;
	case 9:
		if (act->mOwner->GetHeight() <= 0) {
			if (act->mOwner->mFallDistance > 30) {
				RopeAnim(act, 0x91, 1);
				act->mState = 11;
				ApplyPlayerJumpStrength(&act->mOwner->mJump, act->mOwner->mFallDistance);
				act->mOwner->SetColor(1, 255, 0, 0, 0);
				act->mOwner->SetColor(1, 0, 0, 0, .3f);
				StartScreenFade(&gGame.mScrnTex.mColor, 255, 0, 0, 0, 100, 100, 200, 0, .3f);
			} else {
				RopeAnim(act, 0x59, 1);
				act->mState = 10;
			}
		}
		break;
	case 10:
		if (model->IsAnimDone()) {
			XObjChr* owner = act->mOwner;
			owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			owner->mIdleLoops = 3;
			act->mState       = 0;
		}
		break;
	case 11:
		if (model->IsAnimDone()) {
			act->mState = 0;
			RopeAnim(act, 0x8F, 1);
			act->mOwner->mJump.mState = 6;
			MtxP mtx                  = act->mOwner->GetWorldMtx();
			EffectInstance* effect    = fn_800A11A4((EffectInstance*)&gGame.mEvtPtcl, 0x15, 1);
			if (effect != NULL) {
				effect->mtx = mtx;
				UpdateEffectMtx(effect);
			}
			PlayWiiSoundEffect(&gGame.mSound, 0x87, 1.0f, 0.0f);
			PlayWiiSoundEffect(&gGame.mSound, 0xA3, 1.0f, 0.0f);
		}
		break;
	}
}

/**
 * @note Address: 0x80105750
 * @note Size: 0x48
 */
// lets go of a pushed object and resets
void ReleasePushAction(XActPush* act)
{
	XObj* target = act->mTarget;
	if (target != NULL && (target->mStatus.mFlags & 0x0800000000000000ULL)) {
		target->mStatus.mFlags &= ~0x0800000000000000ULL;
	}
	act->Reset();
}

/**
 * @note Address: 0x80105798
 * @note Size: 0xC8
 */
void CancelPlayerPushAction(XActPush* act)
{
	if (act->mState != 0) {
		ReleasePushAction(act);
		act->mState  = 0;
		XObjChr* chr = act->mOwner;
		chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
		chr->mIdleLoops = 3;
	}
}

/**
 * @note Address: 0x80105860
 * @note Size: 0x33C
 */
void XActPush::HandleInput(const CPadOne& pad, f32& moveWeight)
{
	if (mState == 2) {
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL) {
			// letting go of a stops pushing
			if (!(pad.mButton & ((1ULL << RemoteA) | (1ULL << GameCubeA)))) {
				ReleasePushAction(this);
				mState     = 3;
				moveWeight = 0.0f;
			}
		}
	} else if (mState != 0) {
		if (mState == 3) {
		} else if (mState != 4) {
			if (!(pad.mButton & ((1ULL << RemoteA) | (1ULL << GameCubeA)))) {
				mState = 4;
			}
		} else if (pad.mButton & ((1ULL << RemoteA) | (1ULL << GameCubeA))) {
			// a takes hold again, the stick walks away
			mOwner->SetAnim(0x3E, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			mState = 1;
		} else if (GetControlStickMagnitude(&pad) > 0.0f) {
			ReleasePushAction(this);
			XObjChr* chr = mOwner;
			chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			chr->mIdleLoops = 3;
			mState          = 0;
		}
		moveWeight = 0.0f;
	}
}

/**
 * @note Address: 0x80105B9C
 * @note Size: 0x44C
 */
// the Wii passes the player's model where the GameCube passed the anim object
void UpdatePushActionAnimation(XActPush* act, s32 anim, CObj* model, u32 frames, f32 frame, f32 end)
{
	switch (act->mState) {
	case 1:
		if (anim != 0x3E) {
			XObj* target = act->mTarget;
			if (target != NULL) {
				f32 angle = GetFloorFacingAngle(target, act->mOwner->GetPos(), act->mTargetFloor, 1, NULL, NULL);
				if (fpclassify(angle) != FP_NAN) {
					act->mOwner->SetAnim(0x3E, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
					act->mOwner->SetRotationY(angle);
				} else {
					ReleasePushAction(act);
					act->mState = 0;
				}
			}
		} else if (model->IsAnimDone()) {
			act->mOwner->SetAnim(0x3F, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mState       = 2;
			act->mTargetState = 1;
		}
		break;
	case 2:
		if (act->mMoveDirection == 1) {
			if (anim == 0x4B) {
				if (model->IsAnimDone()) {
					act->mOwner->SetAnim(0x40, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
					act->mTargetState = 2;
				}
			} else if (anim != 0x40) {
				act->mOwner->SetAnim(0x4B, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTargetState = 0;
			}
		} else if (act->mMoveDirection == -1) {
			if (anim == 0x4C) {
				if (model->IsAnimDone()) {
					act->mOwner->SetAnim(0x41, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
					act->mTargetState = 2;
				}
			} else if (anim != 0x41) {
				act->mOwner->SetAnim(0x4C, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				act->mTargetState = 0;
			}
		} else if (anim != 0x3F) {
			act->mOwner->SetAnim(0x3F, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mTargetState = 0;
		}
		break;
	case 3:
		if (anim != 0x42) {
			act->mOwner->SetAnim(0x42, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		} else if (model->IsAnimDone()) {
			XObjChr* chr = act->mOwner;
			chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			chr->mIdleLoops = 3;
			act->mState     = 0;
		}
		break;
	case 4:
		// he lets go once the grab anim is ten frames in
		if (anim == 0x3E && model->GetAnimFrame() >= 10.0f) {
			XObjChr* chr = act->mOwner;
			chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			chr->mIdleLoops = 3;
			act->mState     = 0;
		}
		break;
	}
}

/**
 * @note Address: 0x80105FE8
 * @note Size: 0x7D8
 */
void UpdatePushedObject(XActPush* act, u32 frames)
{
	if (!act->mTargetState)
		return;
	XObj* target = act->mTarget;
	if (target != NULL && (target->mStatus.mFlags & 1)) {
		switch (act->mTargetState) {
		case 1: {
			target->mStatus.mFlags |= 0x0800000000000000ULL;
			Vec hand = fn_800E5A2C(act->mOwner);
			Vec diff = *target->GetPos() - hand;
			act->mTargetOffset.Set(diff);
			break;
		}
		case 2: {
			Vec hand  = fn_800E5A2C(act->mOwner);
			f32 angle = WrapAngle(FacingPushEdge(act) - act->mTarget->mMoveRotate.y);
			Mtx rotate;
			PSMTXRotRad(rotate, 'y', angle);
			CVec direction(0, 0, act->mMoveDirection);
			PSMTXMultVec(rotate, &direction, &direction);
			if ((angle > (90 * DEG2RAD - pushAngleTolerance) && angle < (90 * DEG2RAD + pushAngleTolerance))
			    || (angle > (270 * DEG2RAD - pushAngleTolerance) && angle < (270 * DEG2RAD + pushAngleTolerance)))
				act->mPushPositionClamped
				    = SetClampedPushPositionXZ(target, &direction, 1, hand.x + act->mTargetOffset.x, hand.z + act->mTargetOffset.z);
			else
				act->mPushPositionClamped
				    = SetClampedPushPositionXZ(target, &direction, 2, hand.x + act->mTargetOffset.x, hand.z + act->mTargetOffset.z);

			target->OnPushDisplacement(*target->GetPos() - target->mLastPos);
			if (target->mStatus.mFlags & 0x4000000000ULL) {
				// pushed over an edge: it topples
				f32 floor = QueryObjectFloorHeight(target, 0.1f, 0.1f);
				if (floor < target->GetPos()->y - 5.0f) {
					QueryMapFloorHeight(target, floor);
					target->mStatus.mFlags &= ~0x0800000000000000ULL;
					ReleasePushAction(act);
					XObjChr* owner = act->mOwner;
					owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
					owner->mIdleLoops = 3;
					act->mState       = 0;
					target->mStatus.mFlags |= 0x1000000000000000ULL;

					Vec rotation = target->mMoveRotate, speed = target->mMoveSpeed1;
					Vec extent = GetFloorExtent(&target->mFloors, 0);
					Vec topple;
					if ((angle > (90 * DEG2RAD - pushAngleTolerance) && angle < (90 * DEG2RAD + pushAngleTolerance))) {
						rotation.z -= HALF_PI;
						speed.z  = 0.1f;
						topple.z = 0;
						topple.x = extent.x * (2.0f / nw4r::math::FSqrt(3.0f)) / 2.0f;
					} else if ((angle > (270 * DEG2RAD - pushAngleTolerance) && angle < (270 * DEG2RAD + pushAngleTolerance))) {
						rotation.z += HALF_PI;
						speed.z  = 0.1f;
						topple.z = 0;
						topple.x = -(extent.x * (2.0f / nw4r::math::FSqrt(3.0f))) / 2.0f;
					} else if ((angle > (0 * DEG2RAD - pushAngleTolerance) && angle < (0 * DEG2RAD + pushAngleTolerance))) {
						rotation.x += HALF_PI;
						speed.x  = 0.1f;
						topple.x = 0;
						topple.z = extent.z * (2.0f / nw4r::math::FSqrt(3.0f)) / 2.0f;
					} else if ((angle > (180 * DEG2RAD - pushAngleTolerance) && angle < (180 * DEG2RAD + pushAngleTolerance))) {
						rotation.x -= HALF_PI;
						speed.x  = 0.1f;
						topple.x = 0;
						topple.z = -(extent.z * (2.0f / nw4r::math::FSqrt(3.0f))) / 2.0f;
					}
					target->mMoveTarget1.Set(rotation);
					target->mMoveSpeed1.Set(speed);
					topple.y = -(extent.y * (2.0f / nw4r::math::FSqrt(3.0f))) / 2.0f;
					target->mVec714.Set(topple);
				}
			}
			break;
		}
		}
	}
}

} // extern "C"

// chibi robo's tumble action, the GameCube's xacttumble.cpp plus the tumble helpers its
// xactradar.cpp carried: retail 0x801067C0-0x801078C8 (right
// behind the push action). ResetTumbleAction clears the idle effect where the GameCube cleared
// mIdleParticle; FinishTumbleAction is the GameCube's inline FinishTumble emitted out of line
// for the other units that call it, additionally retiring the sleep effect the Wii plays as an
// event effect; XActTumble::HandleInput reads the remote's buttons through gWiiPointer instead
// of the pad trigger. UpdatePlayerTumbleAnimation is the GameCube function of the same name
// with the aobj query replaced by the owner's IsAnimDone/GetAnimId virtuals and the state-10
// particle by an event effect instance.

/**
 * @note Address: 0x801067C0
 * @note Size: 0x40
 */
extern "C" void ResetTumbleAction(XActTumble* act)
{
	act->Reset();
	act->mIdleParticle = NULL;
}

/**
 * @note Address: 0x80106800
 * @note Size: 0x8C
 */
// the GameCube's static inline FinishTumble, a real function on the Wii: XObjC's UpdateObject
// and XObjSpider::State3 call it, and it also retires the tumble sleep effect (event effect 5)
extern "C" void FinishTumbleAction(XActTumble* act)
{
	XObjChr* owner = act->mOwner;
	owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
	owner->mIdleLoops = 3;
	act->mState       = 0;
	fn_800A12F8(gGame.mEvtPtcl.mEffects, 5, TRUE);
}

/**
 * @note Address: 0x8010688C
 * @note Size: 0x4D4
 */
void XActTumble::HandleInput(const CPadOne& pad, f32& moveWeight)
{
	// lying down (2, 16) a button or the stick gets him up; after the battery ran out (5) only a button.
	// Both retails store 3 and 17 in separate blocks (GGTE01 0x800C4628/0x800C47F4, R24J01
	// 0x80106A44/0x80106BDC), which the GameCube switch merges into one ++mState
	if (mState == 2) {
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL
		    && (gWiiPointer.Check(1) || gWiiPointer.Check(2) || GetControlStickMagnitude(&pad) > 0.0f)) {
			mState = 3;
		}
		moveWeight = 0.0f;
	} else if (mState == 16) {
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL
		    && (gWiiPointer.Check(1) || gWiiPointer.Check(2) || GetControlStickMagnitude(&pad) > 0.0f)) {
			mState = 17;
		}
		moveWeight = 0.0f;
	} else if (mState == 5) {
		if (gGame.IsRunning() && gGame.mEvt.mData.mScript == NULL && (gWiiPointer.Check(1) || gWiiPointer.Check(2))) {
			mState = 6;
		}
		moveWeight = 0.0f;
	} else if (mState == 7) {
		moveWeight = 0.8f;
	} else if (mState != 0) {
		moveWeight = 0.0f;
	}
}

static inline void PlayTumbleAnimation(XObjChr* owner, s32 anim, f32 blend)
{
	owner->SetAnim(anim, FALSE, 0.0f, 1.0f, blend, 15.0f);
}

// the GameCube's static inline FinishTumble as the inlines below use it, without the Wii's
// event-effect retire FinishTumbleAction has
static inline void FinishTumble(XActTumble* act, f32 blend)
{
	XObjChr* owner = act->mOwner;
	PlayTumbleAnimation(owner, 0x11, blend);
	owner->mIdleLoops = 3;
	act->mState       = 0;
}

// the tumble effect follows his model matrix; the GameCube spawned a particle on mJObj
static inline void StartTumble(XActTumble* act, s32 anim, XObjChr* owner, s32 next)
{
	if (anim != 0x35 && anim != 0x10D) {
		PlayTumbleAnimation(act->mOwner, 0x35, 0.0f);
		MtxP mtx          = act->mOwner->GetWorldMtx();
		EffectInstance* e = fn_800A11A4(gGame.mEvtPtcl.mEffects, 6, 1);
		if (e != NULL) {
			e->mtx = mtx;
			UpdateEffectMtx(e);
		}
	} else if (owner->IsAnimDone()) {
		PlayTumbleAnimation(act->mOwner, 0x36, 1.0f);
		act->mState = next;
	}
}

static inline void RecoverTumble(XActTumble* act, s32 anim, XObjChr* owner, s32 recovery, f32 blend)
{
	if (anim != recovery)
		PlayTumbleAnimation(act->mOwner, recovery, blend);
	else if (owner->IsAnimDone())
		FinishTumble(act, 1.0f);
}

/**
 * @note Address: 0x80106D60
 * @note Size: 0xB68
 */
// NONMATCHING: in the state-10 carry guard MWCC picks different callee registers (r5/r6/r7/r8
// swaps, same code), and its stack layout puts the effect temporaries at rot@0x8 / pos@0x18 /
// offset@0x28 while this source orders them offset@0x8 / rot@0x14 / pos@0x20; no plausible
// declaration order tried produces the retail slots. In state 11 retail tests the anims
// 0x164..0x166 with one unsigned compare of id - 0x164 against 2, this build with two compares.
extern "C" void UpdatePlayerTumbleAnimation(XActTumble* act, s32 anim, XObjChr* owner, u32 frames, f32 frame, f32 end)
{
	// 1 and 15 knock him over; 2 and 16 keep him down until a button or the idle timer, then 3 and
	// 17 get him up. 4 is the empty battery, 10 comes after five turns on the spot, 12 turns him to
	// face the camera and 13 back. The Wii carries no idle timer here: 16 goes on at once, and 14
	// only releases the pose, the idle particle is now an event effect handled outside
	switch (act->mState) {
	case 1:
		StartTumble(act, anim, owner, 2);
		break;
	case 3:
		RecoverTumble(act, anim, owner, 0x37, 1.0f);
		break;
	case 4:
		if (anim != 0x43)
			PlayTumbleAnimation(act->mOwner, 0x43, 0.0f);
		else if (owner->IsAnimDone()) {
			// battery empty: the stage's script takes over, otherwise he lies there until a button (5)
			if (gGame.GetStatusFlags(0x40000000) && GetStageBatteryDepletedScript() && gGame.GetPlayer()->mParams.mBattery <= 0.0f) {
				if (gGame.mEvt.mData.mScript == NULL)
					StartOrQueueEventScript(&gGame.mEvt, GetStageBatteryDepletedScript(), 0, -1, -1);
			} else {
				act->mState = 5;
			}
		}
		break;
	case 6:
		RecoverTumble(act, anim, owner, 0x1E, 1.0f);
		break;
	case 7:
		RecoverTumble(act, anim, owner, 0xB3, 0.0f);
		break;
	case 8:
		PlayTumbleAnimation(act->mOwner, 0xD4, 0.0f);
		act->mState = 9;
		break;
	case 9:
		if (owner->IsAnimDone())
			FinishTumble(act, 1.0f);
		break;
	case 10: {
		// the carried object picks the wake-up anim: the items he can put down (toothbrush 0x10,
		// spoon 0x15, squirter 0x38) take 0x166, another carried target 0x165; without a carry the
		// remote attachment takes 0x164, and the plain turn takes 0xE6
		if (act->mOwner->mLift.mState == 4) {
			if (IsCarryingTool(act->mOwner->mLift, 0x10) || IsCarryingTool(act->mOwner->mLift, 0x15)
			    || IsCarryingTool(act->mOwner->mLift, 0x38)) {
				PlayTumbleAnimation(act->mOwner, 0x166, 0.0f);
			} else {
				PlayTumbleAnimation(act->mOwner, 0x165, 0.0f);
			}
		} else if (act->mOwner->GetAttachment() == 2) {
			PlayTumbleAnimation(act->mOwner, 0x164, 0.0f);
		} else {
			PlayTumbleAnimation(act->mOwner, 0xE6, 0.0f);
		}
		// the snore effect the GameCube played as particle 0x10005, as a Wii event effect instance
		Vec offset           = { 0.0f, 12.0f, 0.0f };
		CVec pos             = *act->mOwner->GetPos() + offset;
		CVec* scale          = act->mOwner->GetScale();
		Vec rot              = { 0.0f, 0.0f, 0.0f };
		EffectInstance* inst = fn_800A11A4(gGame.mEvtPtcl.mEffects, 5, 1);
		if (inst != NULL) {
			inst->pos   = pos;
			inst->rot   = rot;
			inst->scale = *scale;
			UpdateEffectMtx(inst);
		}
		act->mState = 11;
		break;
	}
	case 11: {
		s32 id = owner->GetAnimId();
		if (id == 0xE6 || (id >= 0x164 && id <= 0x166)) {
			if (owner->IsAnimDone())
				FinishTumble(act, 0.0f);
		} else {
			fn_800A12F8(gGame.mEvtPtcl.mEffects, 5, TRUE);
			act->mState = 0;
		}
	} break;
	case 12:
		act->mSavedYaw = act->mOwner->mMoveRotate.y;
		act->mOwner->SetRotateY(PI + gGame.mMotionControlCamera.mCamera.mView.mAngle.y, 12.0f * DEG2RAD);
		PlayTumbleAnimation(act->mOwner, 0x5D, 0.0f);
		act->mState = 14;
		break;
	case 13:
		act->mOwner->SetRotateY(act->mSavedYaw, 12.0f * DEG2RAD);
		PlayTumbleAnimation(act->mOwner, 0x5F, 0.0f);
		act->mState = 14;
		break;
	case 14:
		act->mIdleParticle = NULL;
		act->mState        = 0;
		break;
	case 15:
		StartTumble(act, anim, owner, 16);
		break;
	case 16:
		act->mState = 17;
		break;
	case 17:
		RecoverTumble(act, anim, owner, 0x37, 1.0f);
		break;
	}
}

// chibi robo's tumble fade and the ring on the floor around him, the GameCube's
// xactradar.cpp tail: retail 0x801078C8-0x80107D40, right behind the tumble action.
// The fade struct is the GameCube's, the draws go through the Wii
// CGs layer; XActCopter::HandleInput reads the remote's B button through gWiiPointer
// where the GameCube read the pad trigger, and plays the descent animation on the
// copter object at _B580.

extern s32 gScreenLeft, gScreenRight, gScreenTop, gScreenBottom;
extern "C" void fn_80108BCC(XActPopperShot* shot); // the shot's impact-detection pass (scan + floor probe)
extern "C" void CheckPopperShotImpact(XActPopperShot* shot, const Vec* pos, BOOL ended);
extern "C" CVec GetRadarDishWorldPosition(XObjRadar* obj);
extern "C" XObj* FindNearestRadarTarget(XActRadar* act);
extern "C" void fn_8010D094(XActRadar* act, s8 near, s8 mid, s8 far);
struct AttachmentValues;

// retires the instance's effect when there is one
static inline void KillInstance(EffectInstance* inst)
{
	if (inst != NULL) {
		RetireEffect(&inst->handle, FALSE);
	}
}

// the GameCube's KillGen: on the Wii a generator is an event-effect instance, so the
// retail code shows the caller's own guard in front of the guarded call
static inline void KillGen(EffectInstance*& gen)
{
	if (gen != NULL) {
		KillInstance(gen);
		gen = NULL;
	}
}

static inline u32 PackRadarColor(const ScrnColorF& c)
{
	return ((u32)c.r << 24) | ((u32)c.g << 16) | ((u32)c.b << 8) | (u32)c.a;
}

enum {
	RadarBeamTurns        = 8,
	RadarBeamRingVertices = 16,
	RadarBeamVertexCount  = 2 * RadarBeamTurns * RadarBeamRingVertices,
};

static void ShadeRadarBeam(u32* colors, u32 base, f32 fade)
{
	for (int turn = 0; turn < RadarBeamTurns; ++turn) {
		for (int step = 0; step < RadarBeamRingVertices; ++step) {
			const int vertex    = 2 * (turn * RadarBeamRingVertices + step);
			const f32 intensity = turn < 2 ? (1.0f / 64) * vertex : 1.0f - (1.0f / 192) * ((turn - 2) * 32 + step);
			colors[vertex]      = base | (u8)(s32)(150.0f * intensity * fade);
			colors[vertex + 1]  = base;
		}
	}
}

static inline f32 TargetPitch(const Vec& from, const Vec& to)
{
	f32 dz = to.z - from.z, dx = to.x - from.x, dy = to.y - from.y;
	f32 pitch = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
	return dy < 0 ? HALF_PI - pitch : pitch - HALF_PI;
}

// clears a shot and its effects, the GameCube's ResetShot
static inline void ResetShot(XActPopperShot* shot)
{
	shot->mActive    = FALSE;
	shot->mHitTarget = NULL;
	ClearParticlePool(&shot->mDust.mPtcl);
	shot->mRing[0].mAmount = 0.0f;
	shot->mRing[1].mAmount = 0.0f;
	KillGen(shot->mGen);
	KillGen(shot->mChargeGen);
}

// turns an angle towards a target by up to 14 degrees per frame, the GameCube's
// homing steer; the short way round is taken when the wrapped delta passes pi
static inline void SteerPopperAngle(f32& angle, f32 target, u32 frames)
{
	f32 delta    = WrapAngle(target - angle);
	f32 distance = delta > PI ? TWO_PI - delta : delta;
	f32 factor   = distance / PI;
	if (delta > PI)
		angle -= DEG2RAD * (14.0f * factor) * frames;
	else
		angle += DEG2RAD * (14.0f * factor) * frames;
}

// fades a landing ring out over time, the GameCube's FadePopperRing
static inline void FadePopperRing(XActPopperRing& ring, u32 frames)
{
	if (ring.mAmount > 0.0f && (ring.mAmount -= 0.05f * frames) < 0.0f)
		ring.mAmount = 0.0f;
}

extern "C" {

/**
 * @note Address: 0x801078C8
 * @note Size: 0xAC
 */
void UpdateTumbleFade(XActTumbleFade* fade, BOOL increase, u32 frames)
{
	if (fade->mActive) {
		if (increase) {
			if (fade->mAmount < 1.0f) {
				if ((fade->mAmount += 0.01f * frames) > 1.0f) {
					fade->mAmount = 1.0f;
				}
			}
		} else if (fade->mAmount > 0.0f) {
			if ((fade->mAmount -= 0.05f * frames) < 0.0f) {
				fade->mAmount = 0.0f;
				fade->mActive = FALSE;
			}
		}
	}
}

// the ring on the floor while he tumbles
/**
 * @note Address: 0x80107974
 * @note Size: 0x2DC
 */
// NONMATCHING: retail builds center and the DrawGsCircle rotation vector as stack temporaries and
// loads the offset's three floats (z, y, x) before storing them; this build passes the rotation floats directly
void DrawTumbleRing(XActTumbleFade* fade, const Vec& pos, f32 angle)
{
	if (fade->mAmount > 0.0f) {
		CVec offset(fade->mOffset);
		Mtx m;
		PSMTXRotRad(m, 'y', angle);
		PSMTXMultVec(m, &offset, &offset);
		Vec center = { pos.x + offset.x, 0.01f + pos.y, pos.z + offset.z }; // just above the floor
		f32 size   = 6.0f * fade->mAmount;
		u32 color  = (u32)(160.0f * fade->mAmount) | 0x641E00;
		DrawGsCircle(&gGame.mGs, 0x18, color, color, center.x, center.y, center.z, size, size, -HALF_PI, 0.0f, 0.0f);
		PrimVertex verts[50];
		f32 outer = size * 0.5f + 1.0f;
		// both retails call sin/cos four times per step (GGTE01 0x800C38C8/0x800C38E0/0x800C3900/0x800C3914,
		// R24J01 0x80107B2C/0x80107B58/0x80107B88/0x80107BAC); the GameCube source caches sin/cos once per step
		for (int i = 0; i < 25; i++) {
			verts[i * 2].pos.x     = center.x - size * std::sinf((TWO_PI / 24) * i) / 2.0f;
			verts[i * 2].pos.z     = center.z + size * std::cosf((TWO_PI / 24) * i) / 2.0f;
			verts[i * 2].pos.y     = center.y;
			verts[i * 2].color     = color;
			verts[i * 2 + 1].pos.x = center.x - outer * std::sinf((TWO_PI / 24) * i);
			verts[i * 2 + 1].pos.z = center.z + outer * std::cosf((TWO_PI / 24) * i);
			verts[i * 2 + 1].pos.y = center.y;
			verts[i * 2 + 1].color = 0;
		}
		DrawGsTriangleVertices(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, verts, 50);
	}
}

// the copter: B or standing still ends the flight
/**
 * @note Address: 0x80107C50
 * @note Size: 0xF0
 */
// NONMATCHING: GC/3.0a5 folds the 7||8 equality tests into a range check
// (subi r0, r4, 7 / cmplwi / bgt) where retail and the GameCube's GC/2.6 emit cmpwi 7,
// cmpwi 8; mState also colors r4 here against retail's r0, the GameCube build kept r4
// live through pad.mTrigger. A switch for the states compiled to a bge tree instead.
void XActCopter::HandleInput(const CPadOne&, f32& moveWeight)
{
	if (mState == 3) {
		if (gWiiPointer.Check(2) || IsPlayerStopped(mOwner)) {
			mState = 4;
			PlayCopterDescentAnimation(&mOwner->mCopterObj);
		}
		moveWeight = 1.0f;
	} else if (mState == 4 || mState == 7 || mState == 8) {
		if (!gWiiPointer.Check(2)) {
			// both retails call IsPlayerStopped again here (GGTE01 0x800C36AC, R24J01 0x80107D08), which the
			// GameCube switch drops
			IsPlayerStopped(mOwner);
		}
		moveWeight = 1.0f;
	} else if (mState != 0) {
		moveWeight = 0.0f;
	}
}

// the propeller joint's bob, the GameCube's UpdateCopterBobbing: the Wii moves the player
// model's "second_null" node where the GameCube walked a joint path
static inline void UpdateCopterBobbing(XActCopter* act, u32 frames, f32 speed)
{
	if (speed > 0.0f) {
		act->mPhase = fmod(speed * frames + act->mPhase, TWO_PI);
		act->mBob   = 0.4f * (f32)sin(act->mPhase) + 0.4f;
	} else if (act->mBob > 0.0f) {
		act->mBob -= 0.2f * frames;
		if (act->mBob <= 0.0f)
			act->mBob = 0.0f;
	}
	act->mOwner->GetResNode("second_null").SetTranslate(0.0f, act->mBob, 0.0f);
}

// flies him while the copter is out
/**
 * @note Address: 0x80107D40
 * @note Size: 0x888
 */
void UpdatePlayerCopterFlight(XActCopter* act, s32 anim, XObjChr* owner, u32 frames, f32 frame, f32 end)
{
	// the flight time (copter parameter 0, in hundredths of a second) fills up while idle and runs down in flight
	if (act->mState == 0) {
		act->mTime = gRefreshRate * ((s32)GetCopterParameter(0) / 100.0f);
	} else if (act->mState == 3) {
		if ((act->mTime -= frames) < 0.0f) {
			act->mTime  = 0.0f;
			act->mState = 4;
		}
	}
	// 1 takes the copter out, 2 puts it away, 3 flies. 4 and 5 come down and 6 lands, 7 (off a rope)
	// and 8 (off a ledge) come down and 9 lands; on the Wii the anim-done flag is the player's
	// IsAnimDone where the GameCube read the aobj flags
	switch (act->mState) {
	case 1:
		if (anim != 0x814) {
			act->mOwner->SetAnim(0x814, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			ShowAndDeployCopter(&act->mOwner->mCopterObj);
		} else if (owner->IsAnimDone()) {
			act->mOwner->SetAnim(0x4A, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState = 0;
		}
		break;
	case 2:
		if (anim != 0x817) {
			act->mOwner->SetAnim(0x817, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			PlayCopterStowAnimation(&act->mOwner->mCopterObj);
		} else if (owner->IsAnimDone()) {
			XObjChr* chr = act->mOwner;
			chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			chr->mIdleLoops = 3;
			act->mState     = 0;
		}
		break;
	case 3:
		UpdateCopterBobbing(act, frames, DEG2RAD * 5);
		break;
	case 4:
		UpdateCopterBobbing(act, frames, -1.0f);
		if (anim != 0x28) {
			act->mOwner->SetAnim(0x28, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			PlayCopterDescentAnimation(&act->mOwner->mCopterObj);
		}
		if (act->mOwner->GetHeight() <= 0.1f) {
			act->mOwner->SetAnim(0x816, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			PlayCopterLandingAnimation(&act->mOwner->mCopterObj);
			act->mState = 6;
		}
		break;
	case 5:
		UpdateCopterBobbing(act, frames, -1.0f);
		if (anim != 0x28) {
			act->mOwner->SetAnim(0x28, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mOwner->mCopterObj.SetAnim(0, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		if (act->mOwner->GetHeight() <= 0.0f || (act->mOwner->GetHeight() <= 1.0f && GetPlayerFloorSlope(act->mOwner).Length() > 0.5f)) {
			act->mOwner->SetAnim(0x816, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			PlayCopterLandingAnimation(&act->mOwner->mCopterObj);
			act->mState = 6;
		}
		break;
	case 6:
		UpdateCopterBobbing(act, frames, -1.0f);
		if (owner->IsAnimDone()) {
			XObjChr* chr = act->mOwner;
			chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			chr->mIdleLoops = 3;
			act->mState     = 0;
		}
		break;
	case 7:
		if (anim != 0x38) {
			act->mOwner->SetAnim(0x38, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			PlayCopterDescentAnimation(&act->mOwner->mCopterObj);
		}
		if (act->mOwner->GetHeight() <= 0.1f) {
			act->mOwner->SetAnim(0x59, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			PlayCopterLandingAnimation(&act->mOwner->mCopterObj);
			act->mState = 9;
		}
		break;
	case 8:
		if (anim != 0x1A) {
			act->mOwner->SetAnim(0x1A, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			PlayCopterDescentAnimation(&act->mOwner->mCopterObj);
		}
		if (act->mOwner->GetHeight() <= 0.1f) {
			act->mOwner->SetAnim(0x1B, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			PlayCopterLandingAnimation(&act->mOwner->mCopterObj);
			act->mState = 9;
		}
		break;
	case 9:
		if (owner->IsAnimDone()) {
			XObjChr* chr = act->mOwner;
			chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			chr->mIdleLoops = 3;
			act->mState     = 0;
		}
		break;
	}
}

// resets one shot and readies its pool and sound actors, the per-shot body of the
// GameCube's InitializePlayerPopperAction loop on a function of its own
/**
 * @note Address: 0x801085C8
 * @note Size: 0x140
 */
void InitPopperShot(XActPopperShot* shot)
{
	ResetShot(shot);
	InitParticlePool(&shot->mDust.mPtcl, shot->mDust.mPtcls, sizeof(CPtclDust2), 40);
	// both retails store these again after ResetShot (R24J01 0x80108654, GGTE01 0x800C1730)
	shot->mRing[0].mAmount = 0.0f;
	shot->mRing[1].mAmount = 0.0f;
	shot->mGen             = NULL;
	shot->mChargeGen       = NULL;
	for (s32 i = 0; i < 2; i++) {
		shot->mSfxActors[i].Reset();
	}
	for (s32 i = 0; i < 2; i++) {
		shot->mSfxActors[i].Create();
	}
}

/**
 * @note Address: 0x80108708
 * @note Size: 0x88
 */
void ResetPopperShot(XActPopperShot* shot)
{
	ResetShot(shot);
}

// fires one shot; kind 1 is the small one. Same field order as the GameCube version:
// on the Wii the joint-attached particles are event-effect instances (pos/rot zero,
// scale one, like the tumble effects) and the launch sound plays through both the
// shot's 3D actor and the flat PlayWiiSoundEffect while the archive mReady flag is 2
/**
 * @note Address: 0x80108790
 * @note Size: 0x43C
 */
// NONMATCHING: retail copies the trail and the first ring position a float at a time, stores the
// homing target in a branch, reads action parameter 31 again for the sound, and fills each effect
// triple scale, rot, pos before fn_800A11A4
void StartPopperShot(XActPopperShot* shot, const Vec& pos, s32 kind, XObj* target, f32 yaw, f32 pitch, f32 power, f32 speed, f32 range,
                     f32 strength)
{
	shot->mActive    = TRUE;
	shot->mHitTarget = NULL;
	Vec position     = pos;
	shot->mPos.Set(position);
	shot->mYaw      = yaw;
	shot->mPitch    = pitch;
	shot->mSpeed    = speed;
	shot->mDistance = 0.0f;
	shot->mRange    = range;
	shot->_28       = power;
	for (s32 i = 0; i < 10; ++i) {
		shot->mHistory[i] = shot->mPos;
	}
	shot->mRing[0].mPos    = pos;
	shot->mRing[0].mAmount = 0.9f;
	shot->mRing[0].mRadius = 100.0f;
	shot->mRing[0].mColor  = 0x00FF0096;
	shot->mStrength        = strength;
	shot->mKind            = kind;
	shot->mHomingTarget    = target;
	Vec effectPos          = { 0.0f, 0.0f, 0.0f };
	Vec effectRot          = { 0.0f, 0.0f, 0.0f };
	Vec effectScale        = { 1.0f, 1.0f, 1.0f };
	EffectInstance* gen    = fn_800A11A4(gGame.mEvtPtcl.mEffects, kind == 1 ? 0x4E : 0x4F, 1);
	if (gen != NULL) {
		gen->pos   = effectPos;
		gen->rot   = effectRot;
		gen->scale = effectScale;
		UpdateEffectMtx(gen);
	}
	shot->mGen         = gen;
	const bool charged = strength >= (s32)GetPlayerActionParameter(31) / 100.0f;
	if (charged) {
		Vec chargePos             = { 0.0f, 0.0f, 0.0f };
		Vec chargeRot             = { 0.0f, 0.0f, 0.0f };
		Vec chargeScale           = { 1.0f, 1.0f, 1.0f };
		EffectInstance* chargeGen = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x50, 1);
		if (chargeGen != NULL) {
			chargeGen->pos   = chargePos;
			chargeGen->rot   = chargeRot;
			chargeGen->scale = chargeScale;
			UpdateEffectMtx(chargeGen);
		}
		shot->mChargeGen = chargeGen;
	}
	s32 sfx              = charged ? (kind == 1 ? 0x200 : 0x203) : (kind == 1 ? 0x78 : 0x202);
	CSound3DActor* actor = shot->mSfxActors[0].mActor;
	if (actor != NULL && actor->detail_StartSound(&actor->mHandle, sfx, NULL) == nw4r::snd::SoundStartable::START_SUCCESS) {
		actor->mHandle.SetVolume(1.0f, 0);
	}
	gGame.mSound.mArchivePlayer.mReady = 2;
	PlayWiiSoundEffect(&gGame.mSound, sfx, 1.0f, 0.0f);
	gGame.mSound.mArchivePlayer.mReady = 1;
	fn_80108BCC(shot);
}

// NONMATCHING: every instruction and the control flow match; the only
// residue is register allocation order: retail binds i, ended, hit, the object-table
// walker and object to r24-r28 in that order while we get object, i, ended, hit,
// walker. Same rotation for f26/f27 on the GetPos loads.

// the detection half of the GameCube's CheckPopperShotImpact, split off on the Wii:
// scans the live objects in reach and the stage map for the first thing the shot
// touches, snaps the position to the contact and leaves the sparks, the sound and the
// ring to CheckPopperShotImpact
/**
 * @note Address: 0x80108BCC
 * @note Size: 0x380
 */
void fn_80108BCC(XActPopperShot* shot)
{
	Vec pos  = shot->mPos;
	BOOL hit = FALSE, ended = FALSE;
	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
		XObj* object = gGame.mXObjs.mObjects[i];
		if (!(object->mStatus.mFlags & 1) || !(object->mStatus.mFlags & 0x10000) || (object->mStatus.mFlags & 0x40000)
		    || (object->mStatus.mFlags & 0x0002000000000000ULL) || (object->mStatus.mFlags & 0x100000))
			continue;
		CVec* objPos = object->GetPos();
		f32 dz = objPos->z - pos.z, dx = objPos->x - pos.x;
		if (nw4r::math::FSqrt(dx * dx + dz * dz) > 100.0f + (0.8f + object->mFloorXZExtent[0]))
			continue;
		CVec push, contact;
		u32 touch = ProbeObjectFloor(object, CVec(pos.x, pos.y, pos.z), CVec(pos.x, pos.y, pos.z), 0.8f, 0.8f, &push, &contact, NULL) & 3;
		if (touch == 3) {
			hit          = TRUE;
			ended        = TRUE;
			shot->mPos.x = contact.x;
			shot->mPos.y = contact.y;
			shot->mPos.z = contact.z;
			if (gGame.mEvt.mData.mScript != NULL)
				shot->mHitTarget = object;
			else
				object->OnHitFromPosition(shot->mPos, shot->mStrength * shot->mKind);
		}
	}
	if (!hit) {
		XObjMapHit ground;
		XObjMap* map = (XObjMap*)gGame.mXObjs.mPools[3].mObjects;
		if (fn_800C98E0(map, &pos, -1, &ground) && pos.y <= ground.mHeight) {
			hit   = TRUE;
			ended = TRUE;
			shot->mPos.Set(Vec(pos));
			shot->mPos.y = ground.mHeight;
		}
	}
	if (!hit)
		return;
	CheckPopperShotImpact(shot, &shot->mPos, ended);
	KillGen(shot->mGen);
	KillGen(shot->mChargeGen);
}

// NONMATCHING: the whole spark loop, the stack Vec literals and the ended
// block match. The residue is one reload: retail reads mSfxActors[1].mActor twice
// (into r3 for the GetHandle test, into r21 for the start block), our compiler keeps
// it live in r21 through both.

// the resolution half of the GameCube's CheckPopperShotImpact, split off on the Wii:
// twenty sparks around the hit, the impact sound through the shot's second actor when
// it isn't playing already, and the landing ring when the shot is done. The GameCube
// version played the sound flat through PlayGameSound and retired the generators
// itself; the Wii leaves the KillGen pair to the caller, fn_80108BCC
/**
 * @note Address: 0x80108F4C
 * @note Size: 0x404
 */
void CheckPopperShotImpact(XActPopperShot* shot, const Vec* pos, BOOL ended)
{
	for (s32 i = 0; i < 20; ++i) {
		f32 angle       = DEG2RAD * (rand() % 360);
		f32 sinAngle    = std::sinf(angle);
		f32 vx          = (sinAngle * (rand() % 100)) / 200.0f;
		f32 cosAngle    = std::cosf(angle);
		f32 vz          = (cosAngle * (rand() % 100)) / 200.0f;
		f32 vy          = (50 + rand() % 80) / 100.0f;
		f32 width       = (200 + rand() % 300) / 500.0f;
		f32 height      = (10 + rand() % 200) / 500.0f;
		CPtclOne* spark = SpawnPoolParticle(&shot->mDust.mPtcl, pos, &(Vec) { width, height, 1.0f }, &(Vec) { vx, vy, vz }, 0xC8C8FFFF);
		if (!spark)
			break;
		spark->mAlpha      = (192 + (rand() & 63)) / 255.0f;
		spark->mAlphaStep  = 0.03f;
		spark->mAngleSpeed = DEG2RAD * ((rand() & 63) - 32);
	}
	u32 sfx = shot->mKind == 1 ? 0x201 : 0x204;
	if (shot->mSfxActors[1].GetHandle() == NULL) {
		CSound3DActor* actor = shot->mSfxActors[1].mActor;
		if (actor != NULL && actor->StartSound(&actor->mHandle, sfx)) {
			actor->mHandle.SetVolume(1.0f, 0);
		}
	}
	if (ended) {
		shot->mActive          = FALSE;
		shot->mRing[1].mPos    = *pos;
		shot->mRing[1].mAmount = 0.9f;
		shot->mRing[1].mRadius = 100.0f;
		shot->mRing[1].mColor  = 0x6464FF96;
	}
}

CVec AddScalarToVectorComponents(const CVec& v, f32 d);

// NONMATCHING: retail fills a zero step vector, sets its z and copies it to the one it
// transforms; the rest is scheduling and stack slots

// steps one shot through the air, the GameCube's UpdatePopperShotFlight: the homing
// steer on the target, the ballistic advance, the range check, the trail history
// and the dust pool. On the Wii the generators are event-effect instances dragged
// to the new position and rotation instead of a JObj joint, and the shot's two
// sound actors follow it while their fades step
/**
 * @note Address: 0x80109350
 * @note Size: 0x8C8
 */
void UpdatePopperShotFlight(XActPopperShot* shot, u32 frames)
{
	if (shot->mActive) {
		XObj* target = shot->mHomingTarget;
		if (target != NULL) {
			Vec aim = AddScalarToVectorComponents(*target->GetPos(), target->GetCollisionHeight() * 0.5f);
			SteerPopperAngle(shot->mYaw, (f32)atan2(aim.x - shot->mPos.x, aim.z - shot->mPos.z), frames);
			SteerPopperAngle(shot->mPitch, TargetPitch(shot->mPos, aim), frames);
		}
		shot->mDistance += shot->mSpeed * frames;
		Mtx translation, yaw, pitch, transform;
		PSMTXTrans(translation, shot->mPos.x, shot->mPos.y, shot->mPos.z);
		PSMTXRotRad(yaw, 'y', shot->mYaw);
		PSMTXRotRad(pitch, 'x', shot->mPitch);
		PSMTXConcat(translation, yaw, transform);
		PSMTXConcat(transform, pitch, transform);
		Vec forward = { 0.0f, 0.0f, shot->mSpeed * frames };
		PSMTXMultVec(transform, &forward, &shot->mPos);
		if (shot->mGen != NULL) {
			shot->mGen->pos = shot->mPos;
			UpdateEffectMtx(shot->mGen);
			Vec rot         = { 0.0f, 0.0f, 0.0f };
			rot.x           = shot->mPitch;
			rot.y           = shot->mYaw;
			shot->mGen->rot = rot;
			UpdateEffectMtx(shot->mGen);
		}
		if (shot->mChargeGen != NULL) {
			shot->mChargeGen->pos = shot->mPos;
			UpdateEffectMtx(shot->mChargeGen);
			Vec rot               = { 0.0f, 0.0f, 0.0f };
			rot.x                 = shot->mPitch;
			rot.y                 = shot->mYaw;
			shot->mChargeGen->rot = rot;
			UpdateEffectMtx(shot->mChargeGen);
		}
		if (shot->mDistance >= shot->mRange) {
			shot->mActive          = FALSE;
			shot->mRing[1].mPos    = shot->mPos;
			shot->mRing[1].mAmount = 0.9f;
			shot->mRing[1].mRadius = 40.0f;
			shot->mRing[1].mColor  = 0x64FF6496;
			KillGen(shot->mGen);
			KillGen(shot->mChargeGen);
		} else {
			fn_80108BCC(shot);
		}
		for (s32 i = 9; i > 0; --i)
			shot->mHistory[i] = shot->mHistory[i - 1];
		shot->mHistory[0] = shot->mPos;
	} else if (shot->mHitTarget) {
		shot->mHitTarget->OnHitFromPosition(shot->mPos, shot->mStrength * shot->mKind);
		shot->mHitTarget = NULL;
	}
	UpdateParticlePool(&shot->mDust.mPtcl, frames);
	FadePopperRing(shot->mRing[0], frames);
	FadePopperRing(shot->mRing[1], frames);
	for (s32 i = 0; i < 2; ++i) {
		CSound3DActor* actor = shot->mSfxActors[i].mActor;
		if (actor != NULL && actor->mHandle.IsAttachedSound()) {
			actor->SetPosition(nw4r::math::VEC3(shot->mPos));
			actor->UpdateFade(frames);
		}
	}
}

// the GameCube's AddScalarToVectorComponents, the homing aim's lift over the target's center
// NONMATCHING: retail keeps the working copy on the stack and copies it out; this build returns it in place
/**
 * @note Address: 0x80109C18
 * @note Size: 0x70
 */
CVec AddScalarToVectorComponents(const CVec& v, f32 d)
{
	CVec t(v);
	t.x += d;
	t.y += d;
	t.z += d;
	return t;
}

// NONMATCHING: same instruction count and frame; the residue is register
// allocation. Retail strength-reduces mRing[j] into three cursors (r29 = &mPos,
// r28 = &mAmount for the three body reads, r30 = shot for guard/radius/color) and
// so needs _savegpr_18; we emit two (pos + base) and land on _savegpr_19, shifting
// every callee colour by one. The mAmount*mRadius / (1-amount)*radius operand
// order is retail's (the GameCube source multiplies the other way round).

// one shot's two rings, drawn only while the projection lands inside the frame's
// bounds and a 0..1 depth. The GameCube's DrawPopperShotRing walked all ten shots
// itself; on the Wii the ten-step loop is a caller of its own at 0x8010BE94 and this
// draws a single shot, the ring math and colors unchanged
/**
 * @note Address: 0x80109C88
 * @note Size: 0x344
 */
void DrawPopperShotRing(XActPopperShot* shot)
{
	for (s32 j = 0; j < 2; j++) {
		if (shot->mRing[j].mAmount > 0.0f) {
			f32 x, y, z;
			gGame.ProjectOffsetToScreen(&shot->mRing[j].mPos, &x, &y, &z, NULL);
			if (x >= gScreenLeft && x < gScreenRight && y >= gScreenTop && y < gScreenBottom && z > 0.0f && z < 1.0f) {
				u32 color  = shot->mRing[j].mColor;
				u32 edge   = color & 0xFFFFFF00;
				u32 center = edge | (u8)((color & 0xFF) * shot->mRing[j].mAmount);
				f32 inner  = shot->mRing[j].mAmount * shot->mRing[j].mRadius;
				f32 outer  = (1.0f - shot->mRing[j].mAmount) * shot->mRing[j].mRadius;
				gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
				DrawGsCircle(&gGame.mGs, 16, (u32)(255.0f * shot->mRing[j].mAmount) | 0xFFFFFF00, 0xFFFFFF00, x, y, 0.0f, 2.0f * inner,
				             2.0f * inner, 0.0f, 0.0f, 0.0f);
				DrawGsCircle(&gGame.mGs, 16, (u32)(128.0f * shot->mRing[j].mAmount) | 0xFFFFFF00, 0xFFFFFF00, x, y, 0.0f, 1.5f * inner,
				             1.5f * inner, 0.0f, 0.0f, 0.0f);
				gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
				DrawGsCircle(&gGame.mGs, 16, edge, center, x, y, 0.0f, outer, outer, 0.0f, 0.0f, 0.0f);
			}
		}
	}
}

// the GameCube's ClearPopperCharge on the Wii's grown charge: retires the two effect
// instances, fades both sound actors out instantly (the retail math is
// gRefreshRate * 0.0f frames) and stops the two charge sounds by their Wii ids
static inline void ClearPopperCharge(XActPopperCharge* charge)
{
	charge->mState = 0;
	charge->mTimer = 0.0f;
	charge->mMtx   = NULL;
	KillGen(charge->mGen);
	KillGen(charge->mChargeGen);
	charge->mSfxActors[0].Stop(0.0f);
	charge->mSfxActors[1].Stop(0.0f);
	StopWiiSfx(&gGame.mSound, 0x1F3, 0.0f);
	StopWiiSfx(&gGame.mSound, 0x1F8, 0.0f);
}

/**
 * @note Address: 0x80109FCC
 * @note Size: 0x148
 */
void ResetPopperCharge(XActPopperCharge* charge)
{
	ClearPopperCharge(charge);
}

// steps the muzzle glow while a shot is charged: the timer fills at one per refresh
// frame, the two generators sit on the joint's matrix column or get dragged to mPos,
// the full-charge glow and its loop sound appear at 1.0, and both actors follow the
// muzzle while their fades step. The GameCube folded this into
// UpdatePlayerPopperAction's tail; on the Wii it's a function of its own
// NONMATCHING: the full-charge effect now has retail's three TRS temporaries and handle
// lifetime (retail fills them scale, rot, pos: likely an unrecovered inline create helper);
// the matrix-position copy, effect-handle reads and sfx-start register schedule differ.
/**
 * @note Address: 0x8010A114
 * @note Size: 0x4B0
 */
void UpdatePopperCharge(XActPopperCharge* charge, u32 frames)
{
	if (charge->mState) {
		if (charge->mTimer < 1.0f) {
			if ((charge->mTimer += (1.0f / gRefreshRate) * frames) > 1.0f) {
				charge->mTimer = 1.0f;
			}
		}
		if (charge->mMtx != NULL) {
			Vec pos      = { charge->mMtx[0][3], charge->mMtx[1][3], charge->mMtx[2][3] };
			charge->mPos = pos;
		} else {
			if (charge->mGen != NULL) {
				charge->mGen->pos = charge->mPos;
				UpdateEffectMtx(charge->mGen);
			}
			if (charge->mChargeGen != NULL) {
				charge->mChargeGen->pos = charge->mPos;
				UpdateEffectMtx(charge->mChargeGen);
			}
		}
		if (charge->mTimer >= 1.0f) {
			if (charge->mChargeGen == NULL) {
				EffectInstance* inst;
				if (charge->mMtx != NULL) {
					inst = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x5C, 1);
					if (inst != NULL) {
						inst->mtx = charge->mMtx;
						UpdateEffectMtx(inst);
					}
				} else {
					Vec pos   = { 0.0f, 0.0f, 0.0f };
					Vec rot   = { 0.0f, 0.0f, 0.0f };
					Vec scale = { 1.0f, 1.0f, 1.0f };
					inst      = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x5C, 1);
					if (inst != NULL) {
						inst->pos   = pos;
						inst->rot   = rot;
						inst->scale = scale;
						UpdateEffectMtx(inst);
					}
				}
				charge->mChargeGen = inst;
			}
			if (!IsWiiSfxPlaying(&gGame.mSound, 0x1F8)) {
				if (charge->mSfxActors[1].GetHandle() == NULL) {
					CSound3DActor* actor = charge->mSfxActors[1].mActor;
					if (actor != NULL
					    && actor->detail_StartSound(&actor->mHandle, 0x1F8, NULL) == nw4r::snd::SoundStartable::START_SUCCESS) {
						actor->mHandle.SetVolume(1.0f, 0);
					}
				}
				gGame.mSound.mArchivePlayer.mReady = 2;
				PlayWiiSoundEffect(&gGame.mSound, 0x1F8, 1.0f, 0.0f);
				gGame.mSound.mArchivePlayer.mReady = 1;
			}
		}
	} else {
		charge->mTimer = 0.0f;
	}
	for (s32 i = 0; i < 2; ++i) {
		CSound3DActor* actor = charge->mSfxActors[i].mActor;
		if (actor != NULL && actor->mHandle.IsAttachedSound()) {
			actor->SetPosition(nw4r::math::VEC3(charge->mPos));
			actor->UpdateFade(frames);
		}
	}
}

// the GameCube's InitializePlayerPopperAction: base Init, ten shots, the charge
// cleared, its two actors reset and made on demand. On the Wii the charge carries a
// last word the GameCube's didn't have
/**
 * @note Address: 0x8010A5C4
 * @note Size: 0x108
 */
void InitializePlayerPopperAction(XActPopper* act, XObjChr* owner)
{
	act->Init(owner);
	for (s32 i = 0; i < 10; ++i) {
		InitPopperShot(&act->mShots.mShot[i]);
	}
	act->mCharge.mState     = 0;
	act->mCharge.mChargeGen = NULL;
	act->mCharge.mGen       = NULL;
	for (s32 i = 0; i < 2; ++i) {
		act->mCharge.mSfxActors[i].Reset();
	}
	for (s32 i = 0; i < 2; ++i) {
		act->mCharge.mSfxActors[i].Create();
	}
	act->mCharge._38 = 0;
}

// the action's reset on the Wii: the base vcall, every shot cleared, then the same
// charge teardown ResetPopperCharge does on its own
// NONMATCHING: register and scheduling residue outside ClearPopperCharge
/**
 * @note Address: 0x8010A6CC
 * @note Size: 0x1FC
 */
void ResetPlayerPopperAction(XActPopper* act)
{
	act->Reset();
	for (s32 i = 0; i < 10; ++i) {
		ResetShot(&act->mShots.mShot[i]);
	}
	ClearPopperCharge(&act->mCharge);
}

// unchanged from the GameCube: only the aiming, flying and
// shot states pin the player in place
/**
 * @note Address: 0x8010A8C8
 * @note Size: 0x64
 */
// NONMATCHING: retail compares the state with 4, 6, 7, 8 and 5 one at a time; this build tests the range
void XActPopper::HandleInput(const CPadOne&, f32& moveWeight)
{
	if (mState >= 4 && mState <= 8) {
		moveWeight = 1.0f;
	} else if (mState != 0) {
		moveWeight = 0.0f;
	}
}

// how many of the ten shot slots are in the air, the GameCube's ActivePopperShots
static inline int ActivePopperShots(XActPopper* act)
{
	int count = 0;
	for (int i = 0; i < 10; ++i) {
		if (act->mShots.mShot[i].mActive) {
			++count;
		}
	}
	return count;
}

// the GameCube's UpdatePlayerPopperAction, rebuilt for the remote: holding the remote
// button while the popper is the active attachment charges (inventory 0x35 gates the
// charge, 0x36 stretches the range), letting go fires a full charge or drops a short
// one. States 1-3 deploy and ready the popper, 4 is the charge, 5-7 fire (6 the
// charged shot), 8 waits on the fire animation, 9 and 10 lower and stow it. Where the
// GameCube scanned the object list for a target the Wii reads the one CGame::Update
// locked, and without a target or the eye camera it aims through the remote's pointer
// NONMATCHING: same control flow and call set as retail; the inlined helpers
// (GetAttachment and the CVec temporaries around the
// pointer ray) still schedule differently
/**
 * @note Address: 0x8010A92C
 * @note Size: 0x14F0
 */
void UpdatePlayerPopperAction(XActPopper* act, s32 anim, XObjChr* owner, u32 frames, f32, f32)
{
	BOOL rangeUpgrade = FindOwnedInventoryItemIndex(act->mOwner->mParams.mInventory.mItems, 0x36) >= 0;
	BOOL canCharge    = FindOwnedInventoryItemIndex(act->mOwner->mParams.mInventory.mItems, 0x35) >= 0;
	// with the popper out (attachment 2), holding the remote button charges a shot
	if (act->mOwner->GetAttachment() == 2) {
		CPad pad(0);
		if ((pad.mPad->mButton & 0x0001000000000010ULL) && canCharge && act->mOwner->mPopperObj.GetAnimId() == 4
		    && !gGame.mEvt.mData.mScript && !gGame.GetStatusFlags(0x400) && act->mOwner->mLift.IsState(0) && act->mOwner->mHang.IsState(0)
		    && act->mOwner->mJump.IsState(0) && act->mOwner->mLadder.IsState(0) && act->mOwner->mRope.IsState(0)
		    && act->mOwner->mPush.IsState(0) && act->mOwner->mTumble.IsState(0)) {
			if (!gGame.GetStatusFlags(0x20)) {
				XActPopperCharge* charge = &act->mCharge;
				charge->mState           = 1;
				Vec pos                  = { 0.0f, 0.0f, 0.0f };
				charge->mPos             = pos;
				charge->mMtx             = act->mOwner->mPopperObj.GetWorldMtx("cannon_C");
				if (charge->mGen == NULL) {
					charge->mGen = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x51, 1);
					if (charge->mGen != NULL) {
						charge->mGen->mtx = charge->mMtx;
						UpdateEffectMtx(charge->mGen);
					}
				}
				if (!IsWiiSfxPlaying(&gGame.mSound, 0x1F3)) {
					if (charge->mSfxActors[0].GetHandle() == NULL) {
						CSound3DActor* actor = charge->mSfxActors[0].mActor;
						if (actor != NULL
						    && actor->detail_StartSound(&actor->mHandle, 0x1F3, NULL) == nw4r::snd::SoundStartable::START_SUCCESS) {
							actor->mHandle.SetVolume(1.0f, 0);
						}
					}
					gGame.mSound.mArchivePlayer.mReady = 2;
					PlayWiiSoundEffect(&gGame.mSound, 0x1F3, 1.0f, 0.0f);
					gGame.mSound.mArchivePlayer.mReady = 1;
				}
				if (charge->mTimer >= 0.5f) {
					act->mState = 4;
				}
			} else {
				act->mState = 0;
				ClearPopperCharge(&act->mCharge);
			}
		} else {
			// letting go of the button: a full charge fires, a short one is dropped
			if (act->mState == 4) {
				if (act->mCharge.mTimer >= 1.0f) {
					act->mState = 6;
				} else {
					act->mState = 0;
				}
			}
			ClearPopperCharge(&act->mCharge);
		}
	}
	act->mShotStrength = 0.0f;
	switch (act->mState) {
	case 1:
		if (anim != 0x81F) {
			act->mOwner->SetAnim(0x81F, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			ShowAndDeployPopper(&act->mOwner->mPopperObj);
			break;
		}
		if (!owner->IsAnimDone()) {
			break;
		}
		act->mOwner->vf290(TRUE);
		act->mState = 2;
		// fall through
	case 2:
		if (anim != 0x821) {
			act->mOwner->SetAnim(0x821, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			PlayPopperRaiseAnimation(&act->mOwner->mPopperObj);
		} else if (owner->IsAnimDone()) {
			act->mOwner->SetAnim(0x822, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			ShowIdlePlayerPopper(&act->mOwner->mPopperObj);
			act->mState = 0;
		}
		break;
	case 3:
		if (anim != 0x822) {
			act->mOwner->SetAnim(0x822, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			ShowIdlePlayerPopper(&act->mOwner->mPopperObj);
		}
		act->mState = 0;
		break;
	case 5: {
		s32 maxShots = GetPopperParameter(3);
		if (ActivePopperShots(act) < maxShots) {
			act->mOwner->mPopperObj.SetAnim(4, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			act->mOwner->mPopperObj.UpdateAnim(0.0f);
			act->mState        = 7;
			act->mShotStrength = (s32)GetPlayerActionParameter(0x1E) / 100.0f;
		}
	}
		// fall through
	case 6:
	case 7:
		if (anim != 0x823 || act->mShotStrength != 0.0f) {
			s32 maxShots = GetPopperParameter(3);
			if (ActivePopperShots(act) < maxShots) {
				CVec pos = act->mOwner->mPopperObj.GetJointPos("cannon_C");
				f32 yaw, pitch;
				XObj* aimObj = gGame.mPointer.mHudObject;
				if (aimObj != NULL) {
					// face the locked target and arc the shot over to it
					Vec aim = aimObj->mToppleOffset;
					yaw     = atan2(aim.x - pos.x, aim.z - pos.z);
					f32 dz  = aim.z - pos.z;
					f32 dx  = aim.x - pos.x;
					f32 dy  = aim.y - pos.y;
					f32 a   = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
					pitch   = dy < 0.0f ? HALF_PI - a : a - HALF_PI;
					if (!gGame.GetStatusFlags(0x100)) {
						act->mOwner->SetRotationY(yaw);
					}
					if (act->mCharge._38 == 0) {
						act->mCharge._38 = 1;
						break;
					}
					act->mCharge._38 = 0;
				} else if (gGame.GetStatusFlags(0x100)) {
					// the eye camera keeps the shot angles on the player
					Vec eyeAim = act->mOwner->GetEyeAim();
					pitch      = eyeAim.x - 0.02617994f;
					yaw        = eyeAim.y - 0.02617994f;
				} else if (gWiiPointer.mPointerValid) {
					CCamera* cam = &gGame.mMotionControlCamera.mCamera;
					if (gGame.mStage == 0xB) {
						// no world ray here: the side of the projected position the pointer is on decides
						const Vec& pos0 = *act->mOwner->GetPos();
						f32 sx, sy, sz;
						GXProject(pos0.x, pos0.y, pos0.z, cam->mViewMtx, &cam->mIsOrtho, cam->mViewport, &sx, &sy, &sz);
						yaw   = gWiiPointer.mPointer.x < sx * cam->mScale ? 4.712389f : 1.5707964f;
						pitch = 0.0f;
						act->mOwner->SetRotationY(yaw);
					} else {
						// unproject the pointer to the near plane and stretch the eye's ray
						// through it to the muzzle's height
						CVec ndc = gWiiPointer.mPointer;
						Vec src  = { ndc.x / cam->mScale, ndc.y, ndc.z };
						CVec point;
						PSMTX44MultVec(cam->mScreenInv, &src, &point);
						CVec start     = point;
						const Vec& eye = cam->mView.mEye;
						CVec dir       = point - eye;
						CVec end       = point + dir;
						if (point.y > eye.y) {
							end.y = eye.y;
						}
						Vec plane[2] = { pos, { 0.0f, 1.0f, 0.0f } };
						if (gGame.GetStatusFlags(0x100)) {
							plane[0].y = eye.y;
						}
						CVec hit;
						IntersectLineWithPlane(&start, &end, &plane[0], &plane[1], &hit);
						yaw    = atan2(hit.x - pos.x, hit.z - pos.z);
						f32 dz = hit.z - pos.z;
						f32 dx = hit.x - pos.x;
						f32 dy = hit.y - pos.y;
						f32 a  = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
						pitch  = dy < 0.0f ? HALF_PI - a : a - HALF_PI;
						act->mOwner->SetRotationY(yaw);
					}
					// the aim runs one frame behind the state, so the first aiming
					// frame only turns and the second one fires
					if (act->mCharge._38 == 0) {
						act->mCharge._38 = 1;
						break;
					}
					act->mCharge._38 = 0;
				} else {
					yaw   = act->mOwner->mMoveRotate.y;
					pitch = 0.0f;
				}
				f32 power = act->mState == 6 ? 3 : 1;
				// in tenths: popper parameter 2 is the speed, 0 the range and 1 the range with the upgrade
				f32 speed = (s32)GetPopperParameter(2) / 10.0f;
				f32 range = (s32)GetPopperParameter(rangeUpgrade) / 10.0f;
				PlayPopperFireAnimation(&act->mOwner->mPopperObj);
				if (act->mShotStrength == 0.0f) {
					act->mShotStrength
					    = act->mState == 6 ? (s32)GetPlayerActionParameter(0x1F) / 100.0f : (s32)GetPlayerActionParameter(0x1E) / 100.0f;
				}
				if (act->mOwner->mBatteryDrains) {
					act->mOwner->mParams.SetBattery(act->mOwner->mParams.mBattery - act->mShotStrength);
				}
				s32 kind = GetAttachmentCountById(&act->mOwner->mAttachments, 2);
				for (s32 i = 0; i < 10; ++i) {
					if (!act->mShots.mShot[i].mActive) {
						StartPopperShot(&act->mShots.mShot[i], pos, kind, NULL, yaw, pitch, power, speed, range, act->mShotStrength);
						break;
					}
				}
			}
			if (act->mState != 6) {
				act->mState = 8;
			}
			ClearPopperCharge(&act->mCharge);
			act->mState = 8;
		} else if (owner->IsAnimDone()) {
			act->mOwner->SetAnim(0x822, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			ShowIdlePlayerPopper(&act->mOwner->mPopperObj);
			act->mState = 0;
		}
		break;
	case 8:
		if (!IsPopperFireAnimationSelected(&act->mOwner->mPopperObj)) {
			ShowIdlePlayerPopper(&act->mOwner->mPopperObj);
			act->mState = 0;
		}
		break;
	case 9:
		if (anim != 0x824) {
			act->mOwner->SetAnim(0x824, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			PlayPopperLowerAnimation(&act->mOwner->mPopperObj);
			break;
		}
		if (!owner->IsAnimDone()) {
			break;
		}
		act->mOwner->vf290(FALSE);
		act->mState = 10;
		// fall through
	case 10:
		if (anim != 0x820) {
			act->mOwner->SetAnim(0x820, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			PlayPopperStowAnimation(&act->mOwner->mPopperObj);
			act->mOwner->vf290(FALSE);
		} else if (owner->IsAnimDone()) {
			XObjChr* chr = act->mOwner;
			chr->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			chr->mIdleLoops = 3;
			act->mState     = 0;
		}
		break;
	}
	for (s32 i = 0; i < 10; ++i) {
		UpdatePopperShotFlight(&act->mShots.mShot[i], frames);
	}
	UpdatePopperCharge(&act->mCharge, frames);
}

// the GameCube's DrawPopperShotParticles: the dust pool behind every shot, with the
// pool wrapper's first virtual run before each draw the way DrawObjectEffects does
// it for the player's own CPtclSet
/**
 * @note Address: 0x8010BE1C
 * @note Size: 0x78
 */
void DrawPopperShotParticles(XActPopper* act)
{
	s32 i;
	XActPopperShot* shot;
	for (i = 0, shot = act->mShots.mShot; i < 10; i++, shot++) {
		shot->mDust.vf08(&gGame.mGs);
		DrawParticlePool(&shot->mDust.mPtcl, &gGame.mGs);
	}
}

// the GameCube's DrawPopperShotRing tail loop on its own: the overlay draw walks all
// ten shots here while DrawPopperShotRing itself stays a per-shot helper
/**
 * @note Address: 0x8010BE94
 * @note Size: 0x4C
 */
void DrawPopperShotRings(XActPopper* act)
{
	s32 i;
	XActPopperShot* shot;
	for (i = 0, shot = act->mShots.mShot; i < 10; i++, shot++) {
		DrawPopperShotRing(shot);
	}
}

// reads the popper muzzle's joint position out for the caller; CGame::Update uses it
// to aim shots from the cannon_C joint of the popper object
/**
 * @note Address: 0x8010BEE0
 * @note Size: 0x68
 */
// NONMATCHING: identical instruction stream; the residue is the mOwner
// load scheduled after the string's address and the string's pool label
Vec fn_8010BEE0(XAction* act)
{
	XObj* popper = &act->mOwner->mPopperObj;
	return popper->GetJointPos("cannon_C");
}

// the GameCube's InitRadarAction: initialize the action, then its full reset
/**
 * @note Address: 0x8010BF48
 * @note Size: 0xE0
 */
void InitRadarAction(XActRadar* act, XObjChr* owner)
{
	act->Init(owner);
	ResetPlayerRadarAction(act);
}

// the GameCube's ResetPlayerRadarAction: back to a cleared target and both beam
// colours fading in from white
/**
 * @note Address: 0x8010C028
 * @note Size: 0xCC
 */
void ResetPlayerRadarAction(XActRadar* act)
{
	act->Reset();
	act->mTarget    = NULL;
	act->mYaw.angle = act->mYaw.targetAngle = act->mYaw.reached = 0.0f;
	act->mPitch.angle = act->mPitch.targetAngle = act->mPitch.reached = 0.0f;
	act->mTargetDistance                                              = NAN;
	StartScreenFade(&act->mBeam.mColor[0], 0, 0, 0, 0, 0xFF, 0x19, 0xFF, 0, 0.0f);
	StartScreenFade(&act->mBeam.mColor[1], 0, 0, 0, 0, 0xFF, 0x19, 0xFF, 0, 0.0f);
	act->mFade = 0.0f;
}

// the Wii's own radar reset: the player reset body, then the aim angles are pushed
// into the radar attachment object's pair at _9B4/_9B8 and the radar loop sound is
// silenced. XObjC::UpdateObject and a spider state call it
/**
 * @note Address: 0x8010C0F4
 * @note Size: 0x118
 */
void fn_8010C0F4(XActRadar* act)
{
	act->Reset();
	act->mTarget    = NULL;
	act->mYaw.angle = act->mYaw.targetAngle = act->mYaw.reached = 0.0f;
	act->mPitch.angle = act->mPitch.targetAngle = act->mPitch.reached = 0.0f;
	act->mTargetDistance                                              = NAN;
	StartScreenFade(&act->mBeam.mColor[0], 0, 0, 0, 0, 0xFF, 0x19, 0xFF, 0, 0.0f);
	StartScreenFade(&act->mBeam.mColor[1], 0, 0, 0, 0, 0xFF, 0x19, 0xFF, 0, 0.0f);
	act->mFade                    = 0.0f;
	act->mOwner->mRadarObj.mYaw   = act->mYaw.angle;
	act->mOwner->mRadarObj.mPitch = act->mPitch.angle;
	if (IsWiiSfxPlaying(&gGame.mSound, 0xB1)) {
		StopWiiSfx(&gGame.mSound, 0xB1, 0.0f);
	}
}

// unchanged from the GameCube: with the radar out (attachment 3)
// he stands still while it comes out, goes away or scans
/**
 * @note Address: 0x8010C20C
 * @note Size: 0x68
 */
// NONMATCHING: retail compares the state with 1 to 5 one at a time; this build tests the range
void XActRadar::HandleInput(const CPadOne&, f32& moveWeight)
{
	if (mOwner->GetAttachment() == 3 && mState >= 1 && mState <= 5) {
		moveWeight = 0.0f;
	}
}

// the GameCube's UpdateRadarTargeting: 1 takes the radar out, 2 puts it away, a scan starts at 3,
// 4 spins the dish a full turn and works out the aim, 5 turns it there and 0 keeps it on the target.
// The Wii hands the owner's anim id and an object to probe IsAnimDone on instead of the GameCube's
// AObj; finishing the draw anim falls back to 0x4a with no idle loops, stowing finishes on 0x11
/**
 * @note Address: 0x8010C274
 * @note Size: 0xC70
 */
// NONMATCHING: scheduling of the u32->f64 frames conversions and a few pointer reloads;
// semantics decoded: the action mirrors its aim into XObjRadar::mYaw/mPitch for the dish
void UpdateRadarTargeting(XActRadar* act, s32 anim, XObj* animObj, u32 frames, f32, f32)
{
	switch (act->mState) {
	case 1:
		if (anim != 0x879) {
			act->mOwner->SetAnim(0x879, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			ActivatePlayerRadar(&act->mOwner->mRadarObj);
		} else if (animObj->IsAnimDone()) {
			act->mOwner->SetAnim(0x4a, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			act->mState     = 0;
			act->mTarget    = NULL;
			act->mYaw.angle = act->mYaw.targetAngle = act->mYaw.reached = 0.0f;
			act->mPitch.angle = act->mPitch.targetAngle = act->mPitch.reached = 0.0f;
			fn_8010D094(act, 0, 0, 0);
		}
		break;
	case 2:
		if (anim != 0x87a) {
			act->mOwner->SetAnim(0x87a, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			DeactivatePlayerRadar(&act->mOwner->mRadarObj);
		} else if (animObj->IsAnimDone()) {
			XObjChr* owner = act->mOwner;
			owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
			owner->mIdleLoops = 3;
			act->mState       = 0;
			act->mTarget      = NULL;
			act->mYaw.angle = act->mYaw.targetAngle = act->mYaw.reached = 0.0f;
			act->mPitch.angle = act->mPitch.targetAngle = act->mPitch.reached = 0.0f;
			fn_8010D094(act, 0, 0, 0);
		}
		break;
	case 3: {
		XObjChr* owner = act->mOwner;
		owner->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		owner->mIdleLoops = 3;
		StartPlayerRadarScan(&act->mOwner->mRadarObj);
		act->mState             = 4;
		act->mTarget            = FindNearestRadarTarget(act);
		act->mYaw.targetAngle   = TWO_PI + act->mYaw.angle;
		act->mYaw.reached       = 0;
		act->mPitch.targetAngle = 0;
		act->mPitch.reached     = 0;
		PlayWiiSoundEffect(&gGame.mSound, 0xB1, 1.0f, 0.0f);
		fn_8010D094(act, 0, 0, 0);
		break;
	}
	case 4:
		if (!act->mYaw.reached) {
			act->mYaw.angle += (TWO_PI / gRefreshRate) * frames;
			if (act->mYaw.angle >= act->mYaw.targetAngle) {
				act->mYaw.angle = WrapAngle(act->mYaw.angle);
				if (act->mTarget) {
					CVec* targetPos       = act->mTarget->GetPos();
					CVec* ownerPos        = act->mOwner->GetPos();
					f32 yaw               = (f32)atan2(targetPos->x - ownerPos->x, targetPos->z - ownerPos->z);
					act->mYaw.targetAngle = WrapAngle(yaw - act->mOwner->mMoveRotate.y);
				} else
					act->mYaw.targetAngle = TWO_PI;
				if (act->mYaw.targetAngle < act->mYaw.angle)
					act->mYaw.targetAngle += TWO_PI;
				act->mYaw.reached = 1;
			}
			act->mOwner->mRadarObj.mYaw = act->mYaw.angle;
		}
		if (!act->mPitch.reached) {
			RadarAimAxis& pitch = act->mPitch;
			if (pitch.angle < pitch.targetAngle) {
				pitch.angle += 3 * DEG2RAD * frames;
				if (pitch.angle >= pitch.targetAngle)
					pitch.reached = 1;
			} else if (pitch.angle > pitch.targetAngle) {
				pitch.angle -= 3 * DEG2RAD * frames;
				if (pitch.angle <= pitch.targetAngle)
					pitch.reached = 1;
			} else
				pitch.reached = 1;
			if (pitch.reached) {
				if (act->mTarget) {
					CVec from               = GetRadarDishWorldPosition(&act->mOwner->mRadarObj);
					CVec to                 = *act->mTarget->GetPos() + (Vec) { 0, act->mTarget->GetCollisionHeight() / 2.f, 0 };
					act->mPitch.targetAngle = TargetPitch(from, to);
				} else
					act->mPitch.targetAngle = 0;
			}
			act->mOwner->mRadarObj.mPitch = act->mPitch.angle;
		}
		if (act->mYaw.reached && act->mPitch.reached) {
			act->mState         = 5;
			act->mYaw.reached   = 0;
			act->mPitch.reached = 0;
		}
		break;
	case 5:
		if (!act->mYaw.reached) {
			act->mYaw.angle += (TWO_PI / gRefreshRate) * frames;
			if (act->mYaw.angle >= act->mYaw.targetAngle) {
				act->mYaw.angle   = act->mYaw.targetAngle;
				act->mYaw.reached = 1;
			}
			act->mOwner->mRadarObj.mYaw = act->mYaw.angle;
		}
		if (!act->mPitch.reached) {
			RadarAimAxis& pitch = act->mPitch;
			if (pitch.angle < pitch.targetAngle) {
				pitch.angle += DEG2RAD * frames;
				if (pitch.angle >= pitch.targetAngle) {
					pitch.angle   = pitch.targetAngle;
					pitch.reached = 1;
				}
			} else if (pitch.angle > pitch.targetAngle) {
				pitch.angle -= DEG2RAD * frames;
				if (pitch.angle <= pitch.targetAngle) {
					pitch.angle   = pitch.targetAngle;
					pitch.reached = 1;
				}
			} else
				pitch.reached = 1;
			act->mOwner->mRadarObj.mPitch = act->mPitch.angle;
		}
		if (act->mYaw.reached && act->mPitch.reached) {
			act->mState = 0;
			if (act->mTarget)
				PlayWiiSoundEffect(&gGame.mSound, 0xB0, 1.0f, 0.0f);
		}
		break;
	case 0:
		if (act->mTarget) {
			u64 flags = act->mTarget->mStatus.mFlags;
			// the target is gone, hidden or being removed: drop it and turn the dish back to the front
			if (!(flags & 1) || !(flags & 0x10000) || (flags & 0x4000000000000000ULL)) {
				act->mTarget          = NULL;
				act->mYaw.targetAngle = TWO_PI;
				fn_8010D094(act, 0, 0, 0);
				act->mState = 5;
			} else {
				CVec from                     = GetRadarDishWorldPosition(&act->mOwner->mRadarObj);
				CVec to                       = *act->mTarget->GetPos() + (Vec) { 0, act->mTarget->GetCollisionHeight() / 2.f, 0 };
				f32 yaw                       = (f32)atan2(to.x - from.x, to.z - from.z);
				act->mYaw.angle               = WrapAngle(yaw - act->mOwner->mMoveRotate.y);
				act->mOwner->mRadarObj.mYaw   = act->mYaw.angle;
				act->mPitch.angle             = TargetPitch(from, to);
				act->mOwner->mRadarObj.mPitch = act->mPitch.angle;
			}
		}
		break;
	}
	if (act->mTarget) {
		CVec from = *act->mOwner->GetPos(), to = *act->mTarget->GetPos();
		f32 dist             = PSVECDistance(&from, &to);
		act->mTargetDistance = dist - (act->mTarget->GetFloorXZExtent() + act->mOwner->GetFloorXZExtent());
		if (act->mTargetDistance < 0)
			act->mTargetDistance = 0;
		if (act->mState == 0) {
			// near, middle or far: each has its own tone and turns the beam red, yellow or blue
			if (act->mTargetDistance < (s32)GetRadarParameter(0) / 100.f) {
				fn_8010D094(act, 1, 0, 0);
			} else if (act->mTargetDistance < (s32)GetRadarParameter(1) / 100.f) {
				fn_8010D094(act, 0, 1, 0);
			} else {
				fn_8010D094(act, 0, 0, 1);
			}
		}
		UpdateScreenFade(&act->mBeam.mColor[0], frames);
		UpdateScreenFade(&act->mBeam.mColor[1], frames);
	} else
		act->mTargetDistance = NAN;
}

// the GameCube's GetRadarDishWorldPosition: the dish joint's world position. Inline: retail
// keeps its "obj1" in .sdata (0x805A1110), not in the file's pool; its callers still call it
/**
 * @note Address: 0x8010CEE4
 * @note Size: 0x14
 */
inline CVec GetRadarDishWorldPosition(XObjRadar* obj)
{
	return obj->GetJointPos("obj1");
}

// the radar's pick, the nearest drawn object that isn't chibi robo himself.
// Both retails initialize nearestDist to NAN, call PSVECDistance on both branches of nearest == NULL,
// overwrite dist with NAN when !(dist < nearestDist), and test fpclassify != FP_NAN (GGTE01 0x800BE778,
// 0x800BE850..0x800BE8E4; R24J01 0x8010CF54, 0x8010CFD4..0x8010D044 with bl __fpclassifyf at 0x8010D040);
// the GameCube source (src/game/xactradar.cpp:363-382) replaces the NAN sentinel with nearest == NULL || distance < nearestDist
/**
 * @note Address: 0x8010CEF8
 * @note Size: 0x19C
 */
extern "C" XObj* FindNearestRadarTarget(XActRadar* act)
{
	XObj* obj;
	CVec pos        = *act->mOwner->GetPos();
	XObj* nearest   = NULL;
	f32 nearestDist = NAN;
	for (int i = 0; i < gGame.mXObjs.mObjectCount; i++) {
		obj = gGame.mXObjs.mObjects[i];
		if ((obj->mStatus.mFlags & 1) && (obj->mStatus.mFlags & 0x10000) && !(obj->mStatus.mFlags & 0x4000000000000000ULL)
		    && (obj->mStatus.mFlags & 0x80000) && (XObj*)act->mOwner != obj && obj->GetKind() < 10000) {
			f32 dist;
			if (nearest == NULL) {
				dist = PSVECDistance(&pos, obj->GetPos());
			} else {
				dist = PSVECDistance(&pos, obj->GetPos());
				if (!(dist < nearestDist)) {
					dist = NAN;
				}
			}
			if (__fpclassifyf(dist) != FP_NAN) {
				nearest     = obj;
				nearestDist = dist;
			}
		}
	}
	return nearest;
}

// the Wii's StartRadarTone, all three tones in one helper: a set flag plays its tone
// (0x1fb near, 0x1fa middle, 0x1f9 far) and turns the beam that band's colour, a clear
// one silences it
/**
 * @note Address: 0x8010D094
 * @note Size: 0x228
 */
extern "C" void fn_8010D094(XActRadar* act, s8 near, s8 mid, s8 far)
{
	if (near) {
		if (!IsWiiSfxPlaying(&gGame.mSound, 0x1FB)) {
			PlayWiiSoundEffect(&gGame.mSound, 0x1FB, 1.0f, 0.0f);
			SetScreenFadeTargetColor(&act->mBeam.mColor[0], 255, 150, 150, 0, 0.5f);
			SetScreenFadeTargetColor(&act->mBeam.mColor[1], 255, 50, 50, 0, 0.5f);
		}
	} else if (IsWiiSfxPlaying(&gGame.mSound, 0x1FB)) {
		StopWiiSfx(&gGame.mSound, 0x1FB, 0.0f);
	}
	if (mid) {
		if (!IsWiiSfxPlaying(&gGame.mSound, 0x1FA)) {
			PlayWiiSoundEffect(&gGame.mSound, 0x1FA, 1.0f, 0.0f);
			SetScreenFadeTargetColor(&act->mBeam.mColor[0], 255, 255, 150, 0, 0.5f);
			SetScreenFadeTargetColor(&act->mBeam.mColor[1], 255, 255, 50, 0, 0.5f);
		}
	} else if (IsWiiSfxPlaying(&gGame.mSound, 0x1FA)) {
		StopWiiSfx(&gGame.mSound, 0x1FA, 0.0f);
	}
	if (far) {
		if (!IsWiiSfxPlaying(&gGame.mSound, 0x1F9)) {
			PlayWiiSoundEffect(&gGame.mSound, 0x1F9, 1.0f, 0.0f);
			SetScreenFadeTargetColor(&act->mBeam.mColor[0], 150, 150, 255, 0, 0.5f);
			SetScreenFadeTargetColor(&act->mBeam.mColor[1], 50, 50, 255, 0, 0.5f);
		}
	} else if (IsWiiSfxPlaying(&gGame.mSound, 0x1F9)) {
		StopWiiSfx(&gGame.mSound, 0x1F9, 0.0f);
	}
}

// fades the radar's marker in while it has something, and spins it
/**
 * @note Address: 0x8010D2BC
 * @note Size: 0xEC
 */
void UpdateRadarBeamAnimation(XActRadar* act, u32 frames)
{
	if (act->mState == 0 && act->mTarget != NULL && act->mOwner->mTumble.mState == 0) {
		if (act->mFade < 1.0f) {
			if ((act->mFade += 0.05f * frames) > 1.0f) {
				act->mFade = 1.0f;
			}
		}
		act->mAngle[0] -= DEG2RAD * 5 * frames;
		act->mAngle[1] -= DEG2RAD * 5 * frames;
	} else if (act->mFade > 0.0f) {
		if ((act->mFade -= 0.05f * frames) < 0.0f) {
			act->mFade = 0.0f;
		}
	}
}

// NONMATCHING: retail shades in two loop nests (2 and 6 turns) on a u16 vertex count that it
// hands to the draw
/**
 * @note Address: 0x8010D3A8
 * @note Size: 0x11A0
 */
extern "C" void DrawRadarTargetBeam(XActRadar* act)
{
	if (act->mFade > 0 && act->mTarget != NULL) {
		CVec origin = GetRadarDishWorldPosition(&act->mOwner->mRadarObj);
		CVec target = *act->mTarget->GetPos() + (Vec) { 0, act->mTarget->GetCollisionHeight() / 2.f, 0 };
		f32 yaw     = atan2(target.x - origin.x, target.z - origin.z);
		f32 pitch   = TargetPitch(origin, target) - DEG2RAD * 3;
		f32 span    = PSVECDistance(&origin, &target) / 20;
		if (span > 1)
			span = 1;
		Mtx trans, scale, rotY, rotX, model;
		PSMTXTrans(trans, origin.x, origin.y, origin.z);
		PSMTXScale(scale, 2, 2, 1);
		PSMTXRotRad(rotY, 'y', yaw);
		PSMTXRotRad(rotX, 'x', pitch);
		PSMTXConcat(trans, rotY, model);
		PSMTXConcat(model, rotX, model);
		PSMTXConcat(model, scale, model);

		Vec vertices[RadarBeamVertexCount];
		u32 colors[RadarBeamVertexCount];
		u16 n     = 0;
		f32 z     = 2.0f;
		f32 phase = act->mAngle[0];
		for (int turn = 0; turn < RadarBeamTurns; ++turn) {
			for (int step = 0; step < RadarBeamRingVertices; ++step) {
				vertices[n].x
				    = (.007f * n + 1) * (std::sinf((TWO_PI / 16) * step) * (.1f * std::sinf((TWO_PI / 16) * turn + act->mAngle[1]) + 1));
				vertices[n].y
				    = (.007f * n + 1) * (std::cosf((TWO_PI / 16) * step) * (.1f * std::sinf((TWO_PI / 16) * turn + act->mAngle[1]) + 1));
				vertices[n].z = z;
				f32 wave      = WrapAngle(phase);
				if (wave > PI)
					wave = 0;
				vertices[n + 1].x = vertices[n].x - ((.5f * std::sinf(wave)) * std::sinf((TWO_PI / 16) * step));
				vertices[n + 1].y = vertices[n].y - ((.5f * std::sinf(wave)) * std::sinf((TWO_PI / 16) * step));
				vertices[n + 1].z = vertices[n].z - 1.5f * std::sinf(wave);
				n += 2;
				z += .1f * span;
				phase += DEG2RAD * 30;
			}
		}
		PSMTXMultVecArray(model, vertices, vertices, n);
		const u32 back  = PackRadarColor(act->mBeam.mColor[0].mColor);
		const u32 front = PackRadarColor(act->mBeam.mColor[1].mColor);
		CGs& gs         = gGame.mGs;
		gs.mCurRenderState->SetCullMode(GX_CULL_BACK);
		ShadeRadarBeam(colors, back, act->mFade);
		DrawGsColoredTrianglePrimitive(&gs, GX_TRIANGLESTRIP, gs.mCamera->mViewMtx, vertices, colors, RadarBeamVertexCount);
		gs.mCurRenderState->SetCullMode(GX_CULL_FRONT);
		ShadeRadarBeam(colors, front, act->mFade);
		DrawGsColoredTrianglePrimitive(&gs, GX_TRIANGLESTRIP, gs.mCamera->mViewMtx, vertices, colors, RadarBeamVertexCount);
		gs.mCurRenderState->SetCullMode(GX_CULL_BACK);
	}
}

} // extern "C"
