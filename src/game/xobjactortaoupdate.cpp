#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cprimitive.h"
#include "game/stagedata.h"
#include "game/xobjs.h"

extern "C" {
extern const s32 lbl_8020C178[];
CVec fn_800621E0(XObj* object);
}

namespace {
const u64 DRAW_OBJECT        = 0x10000ULL;
const u64 MODEL_READ_PENDING = 0x0040000000000000ULL;
const u64 USE_OBJECT_FLOORS  = 0x0200000000000000ULL;

// The joint paths occupy the second half of Tao's retail model constants.
const s32 CARRY_MOUNT_PATH  = 0x48 / sizeof(s32);
const s32 PROP_2A3_PATH     = 0x60 / sizeof(s32);
const s32 PROP_46F_PATH     = 0x74 / sizeof(s32);
const s32 DEFAULT_PROP_PATH = 0x80 / sizeof(s32);

inline XObj* GetPoolObject(const XObjPool& pool, s32 index)
{
	return reinterpret_cast<XObj*>(pool.mObjects + index * pool.mStride);
}

inline void InheritTaoVisibility(XObjActorTao* tao, XObj* prop)
{
	if (tao->mStatus.mFlags & DRAW_OBJECT)
		prop->mStatus.mFlags |= DRAW_OBJECT;
	else
		prop->mStatus.mFlags &= ~DRAW_OBJECT;
}

void ScalePropMount(Mtx mount, XObj* prop, Mtx pose)
{
	Vec jointScale;
	HSD_MtxGetScale(mount, &jointScale);
	const CVec propScale = fn_800621E0(prop);
	Mtx scale;
	PSMTXScale(scale, propScale.x / jointScale.x, propScale.y / jointScale.y, propScale.z / jointScale.z);
	PSMTXConcat(mount, scale, pose);
}

void SetOffsetPropMount(XObjActorTao* tao, HSD_JObj* joint, XObj* prop, f32 offsetZ)
{
	PSMTXCopy(HSD_JObjGetMtxPtr(joint), tao->mPropMountMtx);
	Mtx pose, offset;
	ScalePropMount(tao->mPropMountMtx, prop, pose);
	PSMTXTrans(offset, 0.0f, -10.0f, offsetZ);
	PSMTXConcat(pose, offset, pose);
	HSD_JObjCopyMtx(prop->mJObj, pose);
}
} // namespace

// XObjActorTao::vf148
/**
 * @note Address: 0x8012D870
 * @note Size: 0x1784 (US)
 */
extern "C" void fn_8012D870(XObjActorTao* tao, u32 frames)
{
	fn_80107750(tao, frames);

	CGame& game    = lbl_8025C400;
	u32 carryFlags = tao->_C8C.mFlags;
	if (carryFlags & 0x2F) {
		HSD_JObj* mount = FindJointByPath(tao->mJObj, lbl_8020C178 + CARRY_MOUNT_PATH, 6);
		// Refresh this joint even if the active prop uses a different mount.
		HSD_JObjGetMtxPtr(mount);

		if (carryFlags & 2) {
			const XObjPool& pool = game.mPools[5];
			for (s32 i = 0; i < 64; ++i) {
				XObj* prop = GetPoolObject(pool, i);
				if (prop->GetKind() == 0x102)
					SetOffsetPropMount(tao, mount, prop, 0.0f);
				// This pool follows Tao's visibility for every slot.
				InheritTaoVisibility(tao, prop);
			}
		} else if (carryFlags & 1) {
			const XObjPool& pool = game.mPools[7];
			for (s32 i = 0; i < 15; ++i) {
				XObj* prop = GetPoolObject(pool, i);
				if (prop->GetKind() == 0x159) {
					PSMTXCopy(HSD_JObjGetMtxPtr(mount), tao->mPropMountMtx);
					ScalePropMount(tao->mPropMountMtx, prop, tao->mPropMountMtx);
					HSD_JObjCopyMtx(prop->mJObj, tao->mPropMountMtx);
					InheritTaoVisibility(tao, prop);
				}
			}
		} else if (carryFlags & 4) {
			const XObjPool& pool = game.mPools[13];
			s32 occurrence       = 0;
			for (s32 i = 0; i < 21; ++i) {
				XObj* prop = GetPoolObject(pool, i);
				if (prop->GetKind() == 0xF8 && occurrence++ == tao->mCmd[2]) {
					SetOffsetPropMount(tao, mount, prop, 3.0f);
					// The selected prop's update bypasses the default prop on this frame.
					return;
				}
			}
		} else {
			s32 kind;
			if (carryFlags & 8) {
				kind  = 0x2A3;
				mount = FindJointByPath(tao->mJObj, lbl_8020C178 + PROP_2A3_PATH, 5);
			} else {
				kind  = 0x46F;
				mount = FindJointByPath(tao->mJObj, lbl_8020C178 + PROP_46F_PATH, 3);
			}
			JOBJ_H_ASSERT_TEXT(996, mount, "jobj");
			const XObjPool& pool = game.mPools[19];
			for (s32 i = 0; i < 288; ++i) {
				XObj* prop = GetPoolObject(pool, i);
				if (prop->GetKind() == kind) {
					HSD_JObjCopyMtx(prop->mJObj, HSD_JObjGetMtxPtr(mount));
					InheritTaoVisibility(tao, prop);
				}
			}
		}
	}

	switch (tao->mDefaultPropState) {
	case XObjActorTao::DEFAULT_PROP_LOAD:
		if (tao->mDefaultProp != NULL)
			tao->mDefaultProp->Release();
		if (tao->mDefaultPropPlacement < 0) {
			tao->mDefaultProp = NULL;
		} else {
			CoordInfo placement(fn_8006EDB4(tao->mDefaultPropPlacement));
			tao->mDefaultProp      = fn_80132698(reinterpret_cast<UnkXObjList*>(game._9694), &placement, 0, TRUE);
			tao->mDefaultPropState = XObjActorTao::DEFAULT_PROP_WAIT_FOR_MODEL;
		}
		break;
	case XObjActorTao::DEFAULT_PROP_WAIT_FOR_MODEL:
		if (tao->mDefaultProp != NULL && !(tao->mDefaultProp->mStatus.mFlags & MODEL_READ_PENDING)) {
			game.mStatus.mFlags |= 0x1000ULL;
			tao->mDefaultPropState = XObjActorTao::DEFAULT_PROP_MOUNT;
		}
		break;
	case XObjActorTao::DEFAULT_PROP_MOUNT:
		if (tao->mDefaultPropPlacement >= 0 && tao->mDefaultProp != NULL) {
			tao->mDefaultProp->SetScale(1.0f, 1.0f, 1.0f, 0);
			HSD_JObj* joint = FindJointByPath(tao->mJObj, lbl_8020C178 + DEFAULT_PROP_PATH, 3);
			PSMTXCopy(HSD_JObjGetMtxPtr(joint), tao->mDefaultPropMountMtx);
			Mtx pose;
			ScalePropMount(tao->mDefaultPropMountMtx, tao->mDefaultProp, pose);
			HSD_JObjCopyMtx(tao->mDefaultProp->mJObj, pose);
			InheritTaoVisibility(tao, tao->mDefaultProp);
			tao->mDefaultProp->mStatus.mFlags &= ~USE_OBJECT_FLOORS;
		}
		tao->mActorStatus.mFlags &= ~0x2000U;
		break;
	}
}
