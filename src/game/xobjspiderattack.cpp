#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/stagedata.h"
#include "game/xchr.h"
#include "game/xobjactor.h"
#include "game/xobjs.h"

extern "C" {
extern s32 lbl_8066026C;
CVec fn_800621E0(XObj* object);
}

namespace {
const f32 ATTACK_REACH        = 72.0f;
const f32 ATTACK_STEP         = 0.06f;
const u64 OBJECT_READ_PENDING = 0x0040000000000000ULL;
const u64 USE_OBJECT_FLOORS   = 0x0200000000000000ULL;

enum EffectPhase {
	LOAD_EFFECT = 1,
	WAIT_FOR_EFFECT,
	ATTACH_EFFECT,
};

Vec GetAttackOrigin(XObjSpider* spider)
{
	s32 path[] = { 0, 0, 0, 0, 1, 1, 0, 0 };
	CJObj joint;
	joint.Attach(FindJointByPath(spider->mJObj, path, ARRAY_SIZE(path)));
	return GetJointPosition(joint.mJObj);
}
} // namespace

/**
 * @note Address: 0x800F0090
 * @note Size: 0xAEC
 */
extern "C" void UpdateSpiderShot(XObjSpider* spider, u32)
{
	if (spider->mAttackActive != 1) {
		return;
	}

	const Vec origin      = GetAttackOrigin(spider);
	spider->mAttackReach  = ATTACK_REACH;
	spider->mAttackOrigin = origin;
	spider->mAttackProgress += ATTACK_STEP;
	if (spider->mAttackProgress >= 1.0f) {
		spider->mAttackProgress = 1.0f;
	}

	const Vec& target = spider->mAttackTarget;
	const f32 dx      = target.x - origin.x;
	const f32 dz      = target.z - origin.z;
	Vec& contact      = spider->mContactPoint;
	if (spider->mCarryMode == 3) {
		const f32 dy          = target.y - origin.y;
		const f32 horizontal  = sqrtf(dx * dx + dz * dz);
		const f32 vertical    = sqrtf(dy * dy);
		const f32 inclination = (f32)atan2(horizontal, vertical);
		const f32 angle       = dx > 0.0f ? inclination - HALF_PI : -(HALF_PI + inclination);
		const f32 reachX      = spider->mAttackReach * (f32)cos(angle);
		const f32 reachY      = spider->mAttackReach * (f32)sin(angle);
		contact.x             = spider->mAttackProgress * reachX + origin.x;
		contact.y             = spider->mAttackProgress * reachY + origin.y;
		contact.z             = origin.z;
		spider->mCarry.mPos.Set(origin);
		spider->mCarry.mAngle = (f32)atan2(contact.y - origin.y, contact.x - origin.x);
	} else {
		const f32 angle  = (f32)atan2(dx, dz);
		const f32 reachX = spider->mAttackReach * (f32)sin(angle);
		const f32 reachZ = spider->mAttackReach * (f32)cos(angle);
		contact.x        = spider->mAttackProgress * reachX + origin.x;
		contact.y        = 8.0f;
		contact.z        = spider->mAttackProgress * reachZ + origin.z;
		spider->mCarry.mPos.Set(origin);
		spider->mCarry.mAngle = (f32)atan2(contact.x - origin.x, contact.z - origin.z);
	}

	spider->mFlags.mFlags |= XObjSpider::CAN_HIT_PLAYER;
	if (spider->mAttackProgress >= 1.0f) {
		spider->mAttackActive   = 0;
		spider->mAttackProgress = 0.0f;
		spider->mFlags.mFlags &= ~XObjSpider::CAN_HIT_PLAYER;
	}
}

/**
 * @note Address: 0x800F0B7C
 * @note Size: 0x4EC
 */
extern "C" void LaunchSpiderShot(XObjSpider* spider)
{
	CGame& game      = lbl_8025C400;
	const Vec origin = GetAttackOrigin(spider);
	Vec& target      = spider->mAttackTarget;
	switch (spider->_25C) {
	case 0:
		target.x = origin.x + ATTACK_REACH * (f32)sin(spider->mHeading);
		target.y = origin.y;
		target.z = origin.z + ATTACK_REACH * (f32)cos(spider->mHeading);
		break;
	case 12:
	case 13: {
		const f32 angle = HALF_PI + spider->mHeading;
		target.x        = origin.x + ATTACK_REACH * (f32)sin(angle);
		target.y        = origin.y + ATTACK_REACH * (f32)cos(angle);
		target.z        = origin.z;
		break;
	}
	default:
		target = game.mPlayer->mMoveTranslate;
		break;
	}

	spider->mAttackActive = 1;
	spider->_A48          = 10;
	spider->mCarry.mFlags.mFlags |= CarryInfo::DRAW_MODEL;
	spider->mCarry.mPos.Set(origin);
	const XObjPool& pool   = game.mPools[14];
	XObj* model            = (XObj*)(pool.mObjects + spider->_258 * pool.mStride);
	spider->mCarry.mAngle  = (f32)atan2(target.y - origin.y, target.x - origin.x);
	spider->mCarry.mObject = model;
	spider->mCarry.mPhase  = CarryInfo::START;
	fn_8001E904((CSound*)&game.mSound, 0x12A, 255);
}

/**
 * @note Address: 0x800F1068
 * @note Size: 0x6C8
 */
extern "C" void fn_800F1068(XObjSpider* spider, u32)
{
	CGame& game = lbl_8025C400;
	switch (spider->mEffectOn) {
	case LOAD_EFFECT: {
		XObjActorTao* tao = (XObjActorTao*)game.mPools[11].mObjects;
		if (!tao->IsFree()) {
			break;
		}
		if (spider->mEffect != NULL) {
			spider->mEffect->Release();
		}
		if (spider->mEffectId >= 0) {
			CoordInfo placement(fn_8006EDB4(spider->mEffectId));
			spider->mEffect = fn_80132698((UnkXObjList*)game._9694, &placement, 0, TRUE);
		} else {
			spider->mEffect = NULL;
		}
		++spider->mEffectOn;
	}
		// fall through
	case WAIT_FOR_EFFECT:
		if (spider->mEffect != NULL) {
			if (spider->mEffect->mStatus.mFlags & OBJECT_READ_PENDING) {
				break;
			}
			game.mStatus.mFlags |= 0x1000ULL;
		}
		++spider->mEffectOn;
		// fall through
	case ATTACH_EFFECT: {
		if (spider->mEffectId < 0 || spider->mEffect == NULL) {
			break;
		}
		spider->mEffect->SetScale(1.0f, 1.0f, 1.0f, 0);
		CJObj anchor;
		anchor.Attach(FindJointByPath(spider->mJObj, &lbl_8066026C, 1));
		PSMTXCopy(HSD_JObjGetMtxPtr(anchor.mJObj), spider->mEffectAnchor);

		Vec anchorScale;
		HSD_MtxGetScale(spider->mEffectAnchor, &anchorScale);
		const CVec placementScale = fn_800621E0(spider->mEffect);
		Mtx scale, offset, transform;
		PSMTXScale(scale, placementScale.x / anchorScale.x, placementScale.y / anchorScale.y, placementScale.z / anchorScale.z);
		PSMTXConcat(spider->mEffectAnchor, scale, transform);
		PSMTXTrans(offset, 0.0f, 5.0f, 0.0f);
		PSMTXConcat(transform, offset, transform);
		HSD_JObjCopyMtx(spider->mEffect->mJObj, transform);
		spider->mEffect->mStatus.mFlags &= ~USE_OBJECT_FLOORS;
		break;
	}
	}

	if (spider->mFlags.Check(XObjSpider::UPDATE_MODEL_MOUNTS)) {
		for (s32 i = 0; i < ARRAY_SIZE(spider->mModelMounts); ++i) {
			SpiderModelMount& mount = spider->mModelMounts[i];
			if (mount.mJoint != NULL && mount.mObject != NULL) {
				mount.UpdateTransform();
			}
		}
	}
}
