#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/cprimitive.h"
#include "game/gmath.h"
#include "game/xchr.h"

extern "C" {
extern const s32 lbl_8020BFD0[];
void fn_8011B6C8(CJObj* pose, HSD_JObj* joint);
}

namespace {
const u64 DRAW_OBJECT   = 0x10000ULL;
const u32 CARRY_CHIBI   = 0x100U;
const u32 CHIBI_CARRIED = 0x40000000U;

// Byte offsets into Papa's retail joint paths.
const s32 CHIBI_MOUNT_PATH  = 0xA8 / sizeof(s32);
const s32 CHIBI_FACING_PATH = 0xC0 / sizeof(s32);
const s32 HIDE_JOINT_PATH   = 0xD0 / sizeof(s32);
const s32 SHOW_JOINT_PATH   = 0xE4 / sizeof(s32);

void PlaceProp(HSD_JObj* joint, MtxPtr mount, s32 kind)
{
	Mtx pose, transform;
	switch (kind) {
	case 0x1F4:
		PSMTXRotRad(transform, 'z', -HALF_PI);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, 0.0f, -10.0f, 2.0f);
		break;
	case 0x360:
		PSMTXRotRad(transform, 'x', -HALF_PI);
		PSMTXConcat(mount, transform, pose);
		PSMTXRotRad(transform, 'y', -HALF_PI);
		PSMTXConcat(pose, transform, pose);
		PSMTXTrans(transform, -1.0f, -12.0f, 6.0f);
		break;
	case 0x1D3:
		PSMTXRotRad(transform, 'z', HALF_PI);
		PSMTXConcat(mount, transform, pose);
		PSMTXRotRad(transform, 'y', HALF_PI / 8.0f);
		PSMTXConcat(pose, transform, pose);
		PSMTXTrans(transform, -1.0f, 3.0f, -4.0f);
		break;
	case 0x375:
		PSMTXRotRad(transform, 'z', HALF_PI);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, -5.5f, 3.5f, 0.0f);
		break;
	case 0x3FA:
		PSMTXRotRad(transform, 'z', -HALF_PI);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, 10.0f, -4.0f, 0.0f);
		break;
	case 0x401:
		PSMTXRotRad(transform, 'z', HALF_PI);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, -4.0f, 4.5f, 0.0f);
		break;
	default:
		HSD_JObjCopyMtx(joint, mount);
		return;
	}
	PSMTXConcat(pose, transform, pose);
	HSD_JObjCopyMtx(joint, pose);
}
} // namespace

// XObjActorPapa::vf148
/**
 * @note Address: 0x80129EDC
 * @note Size: 0x1C80 (US)
 */
extern "C" void fn_80129EDC(XObjActorPapa* papa, u32 frames)
{
	fn_80107750(papa, frames);

	CGame& game     = lbl_8025C400;
	XObjChr* player = game.mPlayer;
	CJObj joint;
	if (papa->_C8C.Check(1) || papa->_C8C.Check(2) || papa->_C8C.Check(4) || papa->_C8C.Check(8) || papa->_C8C.Check(0x10)
	    || papa->_C8C.Check(0x20)) {
		s32 kind, poolIndex, count, path;
		// The first set bit chooses the prop and its mount for this frame.
		if (papa->_C8C.mFlags & 1) {
			kind      = 0x1F4;
			poolIndex = 19;
			count     = 288;
			path      = 0x18;
		} else if (papa->_C8C.mFlags & 2) {
			kind      = 0x360;
			poolIndex = 19;
			count     = 288;
			path      = 0x30;
		} else if (papa->_C8C.mFlags & 4) {
			kind      = 0x1D3;
			poolIndex = 7;
			count     = 15;
			path      = 0x48;
		} else if (papa->_C8C.mFlags & 8) {
			kind      = 0x375;
			poolIndex = 5;
			count     = 64;
			path      = 0x60;
		} else if (papa->_C8C.mFlags & 0x10) {
			kind      = 0x3FA;
			poolIndex = 19;
			count     = 288;
			path      = 0x78;
		} else {
			kind      = 0x401;
			poolIndex = 19;
			count     = 288;
			path      = 0x90;
		}
		fn_8011B6C8(&joint, FindJointByPath(papa->mJObj, lbl_8020BFD0 + path / sizeof(s32), 6));
		HSD_JObjGetMtxPtr(joint.mJObj);

		const XObjPool& pool = game.mPools[poolIndex];
		for (s32 i = 0; i < count; ++i) {
			XObj* prop = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
			if (prop->GetKind() == kind) {
				PlaceProp(prop->mJObj, HSD_JObjGetMtxPtr(joint.mJObj), kind);
				if (papa->mStatus.mFlags & DRAW_OBJECT)
					prop->mStatus.mFlags |= DRAW_OBJECT;
				else
					prop->mStatus.mFlags &= ~DRAW_OBJECT;
			}
		}
	}

	if ((papa->mActorStatus.mFlags & CARRY_CHIBI) && (player->_980.mFlags & CHIBI_CARRIED)) {
		fn_8011B6C8(&joint, FindJointByPath(papa->mJObj, lbl_8020BFD0 + CHIBI_MOUNT_PATH, 6));
		Vec position;
		HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &position);
		position.y += 4.0f;
		player->SetPos(position, 0);

		fn_8011B6C8(&joint, FindJointByPath(papa->mJObj, lbl_8020BFD0 + CHIBI_FACING_PATH, 4));
		Vec facing;
		HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &facing);
		f32 yaw = atan2(facing.x - player->mMoveTranslate.x, facing.z - player->mMoveTranslate.z);
		player->SetRotateY(yaw, 0.0f);
	}

	if (papa->mShowModelJoint) {
		fn_8011B6C8(&joint, FindJointByPath(papa->mJObj, lbl_8020BFD0 + SHOW_JOINT_PATH, 5));
		HSD_JObjClearFlags(joint.mJObj, HIDDEN);
	} else {
		fn_8011B6C8(&joint, FindJointByPath(papa->mJObj, lbl_8020BFD0 + HIDE_JOINT_PATH, 5));
		HSD_JObjSetFlags(joint.mJObj, HIDDEN);
	}
}
