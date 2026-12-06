#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/cprimitive.h"
#include "game/gmath.h"
#include "game/xchr.h"

extern "C" const s32 lbl_8020BBB8[];

namespace {
const u64 DRAW_OBJECT             = 0x10000ULL;
const u32 CARRY_CHIBI_WITH_OFFSET = 0x200U;
const u32 CARRY_CHIBI             = 0x100U;
const u32 CHIBI_CARRIED           = 0x40000000U;

// Byte offsets into Jenny's retail model constants.
const s32 PROP_PATH          = 0xF0 / sizeof(s32);
const s32 OFFSET_CARRY_PATH  = 0x168 / sizeof(s32);
const s32 OFFSET_FACING_PATH = 0x180 / sizeof(s32);
const s32 CARRY_PATH         = 0x190 / sizeof(s32);
const s32 FACING_PATH        = 0x1A8 / sizeof(s32);

inline void FaceChibiTowardJoint(XObjActorJenny* jenny, XObjChr* player, s32 path)
{
	CJObj joint;
	joint.Attach(FindJointByPath(jenny->mJObj, lbl_8020BBB8 + path, 4));
	const Vec facing = GetJointPosition(joint.mJObj);
	const f32 yaw    = atan2(facing.x - player->mMoveTranslate.x, facing.z - player->mMoveTranslate.z);
	player->SetRotateY(yaw, 0.0f);
}
} // namespace

// The carry offset is rounded before adding it to the joint's position.
#pragma push
#pragma fp_contract off

// XObjActorJenny::vf148
/**
 * @note Address: 0x801232AC
 * @note Size: 0x16D4 (US)
 */
extern "C" void fn_801232AC(XObjActorJenny* jenny, u32 frames)
{
	fn_80107750(jenny, frames);

	const CGame& game = lbl_8025C400;
	XObjChr* player   = game.mPlayer;
	const u32 flags   = jenny->_C98.mFlags;
	if (flags & 0x1F) {
		s32 kind, slot;
		if (flags & 1) {
			kind = 0x3D;
			slot = 0;
		} else if (flags & 2) {
			kind = 0x3E;
			slot = 1;
		} else if (flags & 4) {
			kind = 0x3F;
			slot = 2;
		} else if (flags & 8) {
			kind = 0x3B;
			slot = 3;
		} else {
			kind = 0x401;
			slot = 4;
		}

		CJObj joint;
		joint.Attach(FindJointByPath(jenny->mJObj, lbl_8020BBB8 + PROP_PATH + 6 * slot, 6));
		// Update the mount matrix even when no matching prop is loaded.
		HSD_JObjGetMtxPtr(joint.mJObj);

		const XObjPool& pool = game.mPools[kind == 0x401 ? 19 : 5];
		const s32 count      = kind == 0x401 ? 288 : 64;
		for (s32 i = 0; i < count; ++i) {
			XObj* prop = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
			if (prop->GetKind() != kind)
				continue;

			MtxPtr mount = HSD_JObjGetMtxPtr(joint.mJObj);
			Mtx pose, transform;
			switch (kind) {
			case 0x3B:
				PSMTXTrans(transform, -2.0f, -2.0f, -10.0f);
				PSMTXConcat(mount, transform, pose);
				break;
			case 0x401:
				PSMTXRotRad(transform, 'z', HALF_PI);
				PSMTXConcat(mount, transform, pose);
				PSMTXTrans(transform, -4.0f, 4.0f, 0.0f);
				PSMTXConcat(pose, transform, pose);
				break;
			default: // 0x3D, 0x3E and 0x3F share the same offset.
				PSMTXRotRad(transform, 'x', 2.0f * HALF_PI);
				PSMTXConcat(mount, transform, pose);
				PSMTXTrans(transform, 0.0f, 0.0f, 10.0f);
				PSMTXConcat(pose, transform, pose);
				break;
			}
			HSD_JObjCopyMtx(prop->mJObj, pose);
			if (jenny->mStatus.mFlags & DRAW_OBJECT)
				prop->mStatus.mFlags |= DRAW_OBJECT;
			else
				prop->mStatus.mFlags &= ~DRAW_OBJECT;
		}
	}

	if ((jenny->mActorStatus.mFlags & CARRY_CHIBI_WITH_OFFSET) && (player->_980.mFlags & CHIBI_CARRIED)) {
		CJObj joint;
		joint.Attach(FindJointByPath(jenny->mJObj, lbl_8020BBB8 + OFFSET_CARRY_PATH, 6));
		Vec position      = GetJointPosition(joint.mJObj);
		const f32 heading = atan2(position.x - jenny->mMoveTranslate.x, position.z - jenny->mMoveTranslate.z);
		const f32 yaw     = heading - HALF_PI;
		position.x += 3.0f * (f32)sin(yaw);
		position.y += 2.0f;
		position.z += 3.0f * (f32)cos(yaw);
		player->SetPos(position, 0);
		FaceChibiTowardJoint(jenny, player, OFFSET_FACING_PATH);
	}

	if ((jenny->mActorStatus.mFlags & CARRY_CHIBI) && (player->_980.mFlags & CHIBI_CARRIED)) {
		CJObj joint;
		joint.Attach(FindJointByPath(jenny->mJObj, lbl_8020BBB8 + CARRY_PATH, 6));
		Vec position = GetJointPosition(joint.mJObj);
		position.y += 2.0f;
		player->SetPos(position, 0);
		FaceChibiTowardJoint(jenny, player, FACING_PATH);
	}
}
#pragma pop
