#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/cparticle.h"
#include "game/gmath.h"
#include "game/xchr.h"

extern "C" {
#include <sysdolphin/random.h>
extern const s32 lbl_8020BE08[];
void fn_80128230(XObjActorMama* mama);
}

namespace {
const u64 DRAW_OBJECT        = 0x10000ULL;
const u64 SCRIPTED_ANIMATION = 0x0008000000000000ULL;
const u32 CARRY_CHIBI        = 0x100U;
const u32 CHIBI_CARRIED      = 0x40000000U;
const u32 CHIBI_ON_FOOT      = 0x20000007U;

// Byte offsets into Mama's retail model constants.
const s32 CHIBI_RELEASE_PATH   = 0x48 / sizeof(s32);
const s32 PARTICLE_ORIGIN_PATH = 0x60 / sizeof(s32);

void SelectProp(XObjActorMama* mama, s32 kind)
{
	fn_80128230(mama);

	u32 flag;
	switch (kind) {
	case 0x40:
		flag = 1;
		break;
	case 0x5B:
		flag = 2;
		break;
	case 0x7D:
		flag = 4;
		break;
	case 0x196:
		flag = 8;
		break;
	case 0x1A1:
		flag = 0x10;
		break;
	case 0x45B:
		flag = 0x20;
		break;
	default:
		if (mama->_A84 != NULL) {
			HSD_JObjClearMtxFlags(mama->_A84->mJObj);
			mama->_A84 = NULL;
		}
		if (mama->mSecondHeldObject != NULL) {
			HSD_JObjClearMtxFlags(mama->mSecondHeldObject->mJObj);
			mama->mSecondHeldObject = NULL;
		}
		return;
	}

	const XObjPool& pool = lbl_8025C400.mPools[kind == 0x40 ? 5 : 19];
	s32 count            = kind == 0x40 ? 64 : 288;
	for (s32 i = 0; i < count; ++i) {
		XObj* prop   = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
		s32 propKind = prop->GetKind();
		if (kind == 0x1A1) {
			if (propKind == 0x1A0) {
				prop->mStatus.mFlags |= DRAW_OBJECT;
				mama->_A84 = prop;
			} else if (propKind == 0x1A1) {
				prop->mStatus.mFlags |= DRAW_OBJECT;
				mama->mSecondHeldObject = prop;
			}
		} else if (propKind == kind) {
			prop->mStatus.mFlags |= DRAW_OBJECT;
			mama->_A84 = prop;
			mama->_C8C.mFlags |= flag;
		}
	}
	// The two-piece prop keeps its mount active even if neither part is loaded.
	if (kind == 0x1A1)
		mama->_C8C.mFlags |= flag;
}
} // namespace

// XObjActorMama::vf158
/**
 * @note Address: 0x801285BC
 * @note Size: 0xCB0 (US)
 */
extern "C" void fn_801285BC(XObjActorMama* mama)
{
	CGame& game     = lbl_8025C400;
	XObjChr* player = game.mPlayer;
	if (mama->mActorStatus.mFlags & 0x400) {
		mama->mActorStatus.mFlags &= ~0x400U;
		mama->_AB0 = 0.0f;
	}
	if (mama->mActorStatus.mFlags & 2) {
		mama->mActorStatus.mFlags &= ~2U;
		fn_8001E904(reinterpret_cast<CSound*>(&game.mSound), 0x9E + HSD_Randi(10), 255);
	}

	s32 argument = mama->mCmd[1];
	switch (mama->mCmd[0]) {
	case 2:
		SelectProp(mama, argument);
		break;
	case 3:
		if (argument == 1) {
			mama->mActorStatus.mFlags |= CARRY_CHIBI;
			player->_980.mFlags = CHIBI_CARRIED;
			player->mPadReset   = FALSE;
			player->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		} else {
			mama->mActorStatus.mFlags &= ~CARRY_CHIBI;
			CJObj joint;
			joint.Attach(FindJointByPath(mama->mJObj, lbl_8020BE08 + CHIBI_RELEASE_PATH, 6));
			Vec position;
			HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &position);
			position.y = mama->mMoveTranslate.y;
			player->SetPos(position, 0);
			player->_980.mFlags = CHIBI_ON_FOOT;
			player->mPadReset   = TRUE;
		}
		break;
	case 4:
		fn_800242A8(reinterpret_cast<CScrnQuake*>(game.mQuake), mama->mCmd[1], mama->mCmd[2], mama->mCmd[3], 0.0f, 0.0f, 0.0f,
		            mama->mCmd[4] / 100.0f);
		break;
	case 5: {
		HSD_AnimJoint* joint       = mama->vfF0(argument);
		HSD_MatAnimJoint* material = mama->vfF4(mama->mCmd[2]);
		HSD_ShapeAnimJoint* shape  = mama->vfF8(argument);
		mama->SetAnim(0, TRUE, joint, material, shape, 0.0f, 1.0f, 1.0f, 10.0f);
		mama->mStatus.mFlags |= SCRIPTED_ANIMATION;
		break;
	}
	case 6: {
		CJObj joint;
		joint.Attach(FindJointByPath(mama->mJObj, lbl_8020BE08 + PARTICLE_ORIGIN_PATH, 5));
		Vec position;
		HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &position);
		const f32 yaw = HSD_JObjGetRotationY(mama->mJObj);
		position.x += 8.0f * (f32)sin(yaw);
		position.y += 1.0f;
		position.z += 8.0f * (f32)cos(yaw);
		const Vec scale    = { 1.0f, 1.0f, 1.0f };
		const Vec rotation = { 0.0f, yaw, 0.0f };
		reinterpret_cast<CParticle*>(game.mParticle)->CreateSRT(0x82, 1, position, scale, rotation, TRUE);
		break;
	}
	default:
		return;
	}
	mama->mCmd[0] = 0;
}
