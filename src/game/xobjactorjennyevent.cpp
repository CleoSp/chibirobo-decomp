#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/xchr.h"

extern "C" {
#include <sysdolphin/random.h>
extern const s32 lbl_8020BBB8[];
void fn_8012527C(XObjActorJenny* jenny);
}

namespace {
const u64 DRAW_OBJECT             = 0x10000ULL;
const u64 SCRIPTED_ANIMATION      = 0x0008000000000000ULL;
const u32 CARRY_CHIBI_WITH_OFFSET = 0x200U;
const u32 CARRY_CHIBI             = 0x100U;
const u32 CHIBI_CARRIED           = 0x40000000U;
const u32 CHIBI_ON_FOOT           = 0x20000007U;

// Byte offsets into Jenny's retail model constants.
const s32 RELEASE_NEAR_PATH = 0x48 / sizeof(s32);
const s32 RELEASE_FAR_PATH  = 0x60 / sizeof(s32);
const s32 RELEASE_PATH      = 0x78 / sizeof(s32);

inline void SelectProp(XObjActorJenny* jenny)
{
	fn_8012527C(jenny);
	const s32 kind = jenny->mCmd[1];
	u32 flag;
	switch (kind) {
	case 0x3D:
		flag = 1;
		break;
	case 0x3E:
		flag = 2;
		break;
	case 0x3F:
		flag = 4;
		break;
	case 0x3B:
		flag = 8;
		break;
	case 0x401:
		flag = 0x10;
		break;
	default:
		if (jenny->_A84 != NULL) {
			HSD_JObjClearMtxFlags(jenny->_A84->mJObj);
			jenny->_A84 = NULL;
		}
		return;
	}

	const XObjPool& pool = lbl_8025C400.mPools[kind == 0x401 ? 19 : 5];
	const s32 count      = kind == 0x401 ? 288 : 64;
	for (s32 i = 0; i < count; ++i) {
		XObj* prop = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
		if (prop->GetKind() == kind) {
			prop->mStatus.mFlags |= DRAW_OBJECT;
			jenny->_A84 = prop;
			jenny->_C98.mFlags |= flag;
		}
	}
}

} // namespace

// Keep the two rounding steps in the midpoint used by the release command.
#pragma push
#pragma fp_contract off

// XObjActorJenny::vf158
/**
 * @note Address: 0x80125514
 * @note Size: 0xDDC (US)
 */
extern "C" void fn_80125514(XObjActorJenny* jenny)
{
	CGame& game     = lbl_8025C400;
	XObjChr* player = game.mPlayer;
	if (jenny->mActorStatus.mFlags & 2) {
		jenny->mActorStatus.mFlags &= ~2U;
		fn_8001E904(reinterpret_cast<CSound*>(&game.mSound), 0x92 + HSD_Randi(10), 255);
	}

	const s32 argument = jenny->mCmd[1];
	switch (jenny->mCmd[0]) {
	case 2:
		if (argument == 8)
			jenny->_C90.mFlags |= 8;
		else
			jenny->_C90.mFlags &= ~8U;
		break;
	case 3:
		SelectProp(jenny);
		break;
	case 4:
	case 5: {
		const u32 carryFlag = jenny->mCmd[0] == 4 ? CARRY_CHIBI_WITH_OFFSET : CARRY_CHIBI;
		if (argument == 1) {
			jenny->mActorStatus.mFlags |= carryFlag;
			player->_980.mFlags = CHIBI_CARRIED;
			player->mPadReset   = FALSE;
			player->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			break;
		}

		jenny->mActorStatus.mFlags &= ~carryFlag;
		CJObj joint;
		Vec position;
		if (carryFlag == CARRY_CHIBI_WITH_OFFSET) {
			joint.Attach(FindJointByPath(jenny->mJObj, lbl_8020BBB8 + RELEASE_NEAR_PATH, 6));
			position = GetJointPosition(joint.mJObj);
			joint.Attach(FindJointByPath(jenny->mJObj, lbl_8020BBB8 + RELEASE_FAR_PATH, 6));
			const Vec other = GetJointPosition(joint.mJObj);
			position.x -= (position.x - other.x) * 0.5f;
			position.y = jenny->mMoveTranslate.y;
			position.z -= (position.z - other.z) * 0.5f;
		} else {
			joint.Attach(FindJointByPath(jenny->mJObj, lbl_8020BBB8 + RELEASE_PATH, 6));
			position = GetJointPosition(joint.mJObj);
		}
		player->SetPos(position, 0);
		player->_980.mFlags = CHIBI_ON_FOOT;
		player->mPadReset   = TRUE;
		break;
	}
	case 7: {
		HSD_AnimJoint* joint       = jenny->vfF0(argument);
		HSD_MatAnimJoint* material = jenny->vfF4(jenny->mCmd[2]);
		HSD_ShapeAnimJoint* shape  = jenny->vfF8(argument);
		jenny->SetAnim(0, TRUE, joint, material, shape, 0.0f, 1.0f, 1.0f, 10.0f);
		jenny->mStatus.mFlags |= SCRIPTED_ANIMATION;
		break;
	}
	case 8:
		if (argument == 0 || argument == 1)
			jenny->_CA0 = argument == 0;
		else
			return;
		break;
	default:
		return;
	}
	jenny->mCmd[0] = 0;
}
#pragma pop
