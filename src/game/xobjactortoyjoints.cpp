#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobjset.h"
#include "game/cprimitive.h"
#include "game/gmath.h"
#include "game/stagedata.h"
#include "game/xchr.h"
#include "game/xobjs.h"

extern "C" {
extern const s32 lbl_8020B6C8[];
extern f32 sHockJointAngle;    // Rotation shared by the 0x6F actors.
extern u8 sHockJointAngleInit; // Initialization guard for the shared angle.
CVec fn_800621E0(XObj* object);
}

namespace {
const u64 DRAW_OBJECT        = 0x10000ULL;
const u64 MODEL_READ_PENDING = 0x0040000000000000ULL;
const u64 USE_OBJECT_FLOORS  = 0x0200000000000000ULL;
const u64 OBJECT_LOADED      = 0x1000ULL;

// Byte offsets within the retail toy model data.
const s32 HELD_PROP_PATH         = 0x154 / sizeof(s32);
const s32 SCALED_PROP_PATH       = 0x178 / sizeof(s32);
const s32 LOADED_PROP_PATH       = 0x194 / sizeof(s32);
const s32 JOINT_6F_HIDDEN_PATH   = 0x1B0 / sizeof(s32);
const s32 JOINT_6F_VISIBLE_PATH  = 0x1C8 / sizeof(s32);
const s32 JOINT_6F_ROTATE_PATH   = 0x1E0 / sizeof(s32);
const s32 JOINT_117_VISIBLE_PATH = 0x1F0 / sizeof(s32);
const s32 JOINT_117_HIDDEN_PATH  = 0x1FC / sizeof(s32);
const s32 FIRST_SCALE_1FB_PATH   = 0x208 / sizeof(s32);
const s32 SECOND_SCALE_1FB_PATH  = 0x224 / sizeof(s32);

void SetJointScale(HSD_JObj* root, const s32* path, s32 depth, f32 scale)
{
	CJObj joint;
	joint.Attach(FindJointByPath(root, path, depth));
	joint.SetScale(scale, scale, scale, 0);
}

void InheritVisibility(const XObjActorToy* toy, XObj* prop)
{
	if (toy->mStatus.mFlags & DRAW_OBJECT)
		prop->mStatus.mFlags |= DRAW_OBJECT;
	else
		prop->mStatus.mFlags &= ~DRAW_OBJECT;
}

void MountScaledProp(XObj* prop, MtxPtr mount, Mtx cache)
{
	PSMTXCopy(mount, cache);
	Vec scale;
	HSD_MtxGetScale(cache, &scale);
	const CVec propScale = fn_800621E0(prop);
	Mtx offset, pose;
	PSMTXScale(offset, propScale.x / scale.x, propScale.y / scale.y, propScale.z / scale.z);
	PSMTXConcat(cache, offset, pose);
	PSMTXTrans(offset, 0.0f, -6.5f, 0.0f);
	PSMTXConcat(pose, offset, pose);
	PSMTXRotRad(offset, 'y', HALF_PI / 8.0f);
	PSMTXConcat(pose, offset, pose);
	HSD_JObjCopyMtx(prop->mJObj, pose);
}

void UpdateHeldProp(XObjActorToy* toy, const XObjPool& pool)
{
	const u32 flags = toy->_C84.mFlags;
	if (!(flags & 0x9F))
		return;

	CJObj joint;
	joint.Attach(FindJointByPath(toy->mJObj, lbl_8020B6C8 + HELD_PROP_PATH, 9));
	// Refresh the shared mount before looking through the prop pool.
	HSD_JObjGetMtxPtr(joint.mJObj);

	s32 kind;
	if (flags & 1)
		kind = 0x3D;
	else if (flags & 2)
		kind = 0x3E;
	else if (flags & 4)
		kind = 0x3F;
	else if (flags & 8)
		kind = 0x3B;
	else if (flags & 0x80)
		kind = 0x21D;
	else
		kind = 0x21E;

	for (s32 i = 0; i < 64; ++i) {
		XObj* prop = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
		if (prop->GetKind() != kind)
			continue;

		if (kind == 0x21D) {
			CJObj scaledMount;
			scaledMount.Attach(FindJointByPath(toy->mJObj, lbl_8020B6C8 + SCALED_PROP_PATH, 7));
			MountScaledProp(prop, HSD_JObjGetMtxPtr(scaledMount.mJObj), toy->mAttachedPropMtx);
		} else {
			Mtx transform, pose;
			if (kind == 0x21E)
				prop->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);

			MtxPtr mount = HSD_JObjGetMtxPtr(joint.mJObj);
			if (kind == 0x21E) {
				PSMTXRotRad(transform, 'z', HALF_PI);
				PSMTXConcat(mount, transform, pose);
				PSMTXTrans(transform, 0.0f, -4.5f, -0.5f);
				PSMTXConcat(pose, transform, pose);
			} else if (kind == 0x3B) {
				PSMTXTrans(transform, -2.0f, -2.0f, -10.0f);
				PSMTXConcat(mount, transform, pose);
			} else {
				PSMTXRotRad(transform, 'y', -HALF_PI);
				PSMTXConcat(mount, transform, pose);
				PSMTXTrans(transform, 0.0f, -2.0f, 8.0f);
				PSMTXConcat(pose, transform, pose);
			}
			HSD_JObjCopyMtx(prop->mJObj, pose);
		}
		InheritVisibility(toy, prop);
	}
}
} // namespace

// Model scale for toy kind 0x1FB.
extern "C" void UpdateFunkyFJointScale(XObjActorToy* toy, u32)
{
	SetJointScale(toy->mJObj, lbl_8020B6C8 + FIRST_SCALE_1FB_PATH, 7, toy->_9A8);
	SetJointScale(toy->mJObj, lbl_8020B6C8 + SECOND_SCALE_1FB_PATH, 7, toy->_9A8);
}

// Model scale for toy kind 0x159.
extern "C" void UpdateBBJointScale(XObjActorToy* toy, u32)
{
	const s32 first[]  = { 0, 2 };
	const s32 second[] = { 0, 7 };
	SetJointScale(toy->mJObj, first, ARRAY_SIZE(first), toy->_9A8);
	SetJointScale(toy->mJObj, second, ARRAY_SIZE(second), toy->_9A8);
}

// The script controls the visibility of one joint on toy kind 0x117.
extern "C" void UpdateFafaJointVisibility(XObjActorToy* toy, u32)
{
	const bool visible = (toy->_2098.mFlags & 8) != 0;
	const s32 path     = visible ? JOINT_117_VISIBLE_PATH : JOINT_117_HIDDEN_PATH;
	CJObj joint;
	joint.Attach(FindJointByPath(toy->mJObj, lbl_8020B6C8 + path, 3));
	if (visible)
		HSD_JObjClearFlags(joint.mJObj, HIDDEN);
	else
		HSD_JObjSetFlags(joint.mJObj, HIDDEN);
}

// Scripted joint visibility and rotation for toy kind 0x6F.
extern "C" void UpdateHockJoints(XObjActorToy* toy, u32)
{
	const bool hidden = (toy->_2098.mFlags & 1) != 0;
	const s32 path    = hidden ? JOINT_6F_HIDDEN_PATH : JOINT_6F_VISIBLE_PATH;
	CJObj joint;
	joint.Attach(FindJointByPath(toy->mJObj, lbl_8020B6C8 + path, 6));
	if (hidden)
		HSD_JObjSetFlags(joint.mJObj, HIDDEN);
	else
		HSD_JObjClearFlags(joint.mJObj, HIDDEN);

	if (sHockJointAngleInit == 0) {
		sHockJointAngleInit = 1;
		sHockJointAngle     = 0.0f;
	}
	if (toy->_990 == 1) {
		joint.Attach(FindJointByPath(toy->mJObj, lbl_8020B6C8 + JOINT_6F_ROTATE_PATH, 4));
		sHockJointAngle += 0.4f;
		if (sHockJointAngle >= TWO_PI) {
			toy->_990       = 0;
			sHockJointAngle = 0.0f;
		}
		joint.SetRotationZ(sHockJointAngle, 0);
	}
}

// Movement, held props, and asynchronously loaded attachments for toy kind 0xF.
extern "C" void UpdateTonpy(XObjActorToy* toy, u32 frames)
{
	CGame& game = lbl_8025C400;
	if (toy->_2098.mFlags & 1) {
		const Vec& player = game.mPlayer->mMoveTranslate;
		toy->_988         = atan2(player.x - toy->mMoveTranslate.x, player.z - toy->mMoveTranslate.z);
		toy->SetRotateY(toy->_988, 0.0f);
	}

	toy->mMoveTranslate.x += 0.1f * (toy->mPendingMotion.x * (f32)frames);
	toy->mMoveTranslate.z += 0.1f * (toy->mPendingMotion.z * (f32)frames);
	toy->mPendingMotion.Set(0.0f, 0.0f, 0.0f);
	UpdateHeldProp(toy, game.mPools[5]);

	for (s32 i = 0; i < ARRAY_SIZE(toy->mAttachments); ++i) {
		XObjActorToy::Attachment& attachment = toy->mAttachments[i];
		switch (attachment.mState) {
		case XObjActorToy::Attachment::REQUESTED:
			if (attachment.mObject != NULL)
				attachment.mObject->Release();
			if (attachment.mPlacementIndex < 0) {
				attachment.mObject = NULL;
			} else {
				CoordInfo placement(fn_8006EDB4(attachment.mPlacementIndex));
				attachment.mObject = fn_80132698(reinterpret_cast<UnkXObjList*>(game._9694), &placement, 0, TRUE);
			}
			++attachment.mState;
			break;
		case XObjActorToy::Attachment::LOADING:
			if (attachment.mObject != NULL) {
				if (attachment.mObject->mStatus.mFlags & MODEL_READ_PENDING)
					break;
				game.mStatus.mFlags |= OBJECT_LOADED;
			}
			++attachment.mState;
			// Fall through to mount the object on the frame the read finishes.
		case XObjActorToy::Attachment::MOUNTED: {
			XObj* prop = attachment.mObject;
			if (attachment.mPlacementIndex < 0 || prop == NULL)
				break;
			prop->SetScale(1.0f, 1.0f, 1.0f, 0);
			CJObj joint;
			joint.Attach(FindJointByPath(toy->mJObj, lbl_8020B6C8 + LOADED_PROP_PATH, 7));
			MountScaledProp(prop, HSD_JObjGetMtxPtr(joint.mJObj), attachment.mMountMtx);
			InheritVisibility(toy, prop);
			prop->mStatus.mFlags &= ~USE_OBJECT_FLOORS;
			break;
		}
		}
	}
}
