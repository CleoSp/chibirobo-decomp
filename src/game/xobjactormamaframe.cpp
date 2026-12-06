#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/cprimitive.h"
#include "game/gmath.h"
#include "game/xchr.h"

extern "C" const s32 lbl_8020BE08[];

namespace {
const u64 DRAW_OBJECT   = 0x10000ULL;
const u32 CARRY_CHIBI   = 0x100U;
const u32 CHIBI_CARRIED = 0x40000000U;

// Byte offsets into Mama's retail model constants.
const s32 PRIMARY_PROP_PATH   = 0x8C / sizeof(s32);
const s32 SECONDARY_PROP_PATH = 0xA4 / sizeof(s32);
const s32 CHIBI_MOUNT_PATH    = 0xBC / sizeof(s32);
const s32 CHIBI_FACING_PATH   = 0xD4 / sizeof(s32);

void PlaceProp(HSD_JObj* prop, MtxPtr mount, s32 kind)
{
	Mtx pose, transform;
	switch (kind) {
	case 0x40:
	case 0x5B:
		PSMTXRotRad(transform, 'z', -HALF_PI / 2.0f);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, 0.0f, -3.0f, 0.0f);
		PSMTXConcat(pose, transform, pose);
		break;
	case 0x7D:
		PSMTXRotRad(transform, 'y', 1.1780972f);
		PSMTXConcat(mount, transform, pose);
		break;
	case 0x196:
		PSMTXRotRad(transform, 'x', -HALF_PI);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, 2.5f, -3.0f, -8.5f);
		PSMTXConcat(pose, transform, pose);
		PSMTXRotRad(transform, 'y', 1.1780972f);
		PSMTXConcat(pose, transform, pose);
		break;
	case 0x1A0:
		PSMTXRotRad(transform, 'z', -HALF_PI / 8.0f);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, 0.0f, -4.5f, 0.0f);
		PSMTXConcat(pose, transform, pose);
		break;
	case 0x1A1:
		PSMTXRotRad(transform, 'x', -1.1780972f);
		PSMTXConcat(mount, transform, pose);
		PSMTXTrans(transform, 0.0f, -3.5f, -3.0f);
		PSMTXConcat(pose, transform, pose);
		PSMTXRotRad(transform, 'z', -HALF_PI);
		PSMTXConcat(pose, transform, pose);
		break;
	case 0x45B:
		PSMTXRotRad(transform, 'y', -1.3744469f);
		PSMTXConcat(mount, transform, pose);
		PSMTXRotRad(transform, 'z', HALF_PI);
		PSMTXConcat(pose, transform, pose);
		PSMTXRotRad(transform, 'x', 0.0f);
		PSMTXConcat(pose, transform, pose);
		PSMTXTrans(transform, -4.5f, -6.0f, 0.0f);
		PSMTXConcat(pose, transform, pose);
		break;
	default:
		HSD_JObjCopyMtx(prop, mount);
		return;
	}
	HSD_JObjCopyMtx(prop, pose);
}
} // namespace

// XObjActorMama::vf148
/**
 * @note Address: 0x8012684C
 * @note Size: 0x19C4 (US)
 */
extern "C" void fn_8012684C(XObjActorMama* mama, u32 frames)
{
	fn_80107750(mama, frames);

	CGame& game     = lbl_8025C400;
	XObjChr* player = game.mPlayer;
	if (mama->_C8C.mFlags & 0x3F) {
		CJObj primary, secondary;
		primary.Attach(FindJointByPath(mama->mJObj, lbl_8020BE08 + PRIMARY_PROP_PATH, 6));
		secondary.Attach(FindJointByPath(mama->mJObj, lbl_8020BE08 + SECONDARY_PROP_PATH, 6));
		HSD_JObjGetMtxPtr(primary.mJObj);

		u32 flags = mama->_C8C.mFlags;
		s32 kind;
		if (flags & 1)
			kind = 0x40;
		else if (flags & 2)
			kind = 0x5B;
		else if (flags & 4)
			kind = 0x7D;
		else if (flags & 8)
			kind = 0x196;
		else if (flags & 0x10)
			kind = 0x1A1;
		else
			kind = 0x45B;

		const XObjPool& pool = game.mPools[kind == 0x40 ? 5 : 19];
		const s32 count      = kind == 0x40 ? 64 : 288;
		for (s32 i = 0; i < count; ++i) {
			XObj* prop      = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
			s32 propKind    = prop->GetKind();
			HSD_JObj* mount = primary.mJObj;
			if (kind == 0x1A1 && propKind == 0x1A0)
				mount = secondary.mJObj;
			else if (propKind != kind)
				continue;

			// The retail sine result goes unused, but the phase still advances.
			if (propKind == 0x196)
				++mama->_994;
			PlaceProp(prop->mJObj, HSD_JObjGetMtxPtr(mount), propKind);
			if (mama->mStatus.mFlags & DRAW_OBJECT)
				prop->mStatus.mFlags |= DRAW_OBJECT;
			else
				prop->mStatus.mFlags &= ~DRAW_OBJECT;
		}
	}

	if ((mama->mActorStatus.mFlags & CARRY_CHIBI) && (player->_980.mFlags & CHIBI_CARRIED)) {
		CJObj joint;
		joint.Attach(FindJointByPath(mama->mJObj, lbl_8020BE08 + CHIBI_MOUNT_PATH, 6));
		Vec position;
		HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &position);
		position.y += 2.0f;
		player->SetPos(position, 0);

		joint.Attach(FindJointByPath(mama->mJObj, lbl_8020BE08 + CHIBI_FACING_PATH, 5));
		Vec facing;
		HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &facing);
		f32 yaw = atan2(facing.x - player->mMoveTranslate.x, facing.z - player->mMoveTranslate.z);
		player->SetRotateY(yaw, 0.0f);
	}
}
