#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/xchr.h"

#include <stdlib.h>

extern "C" {
extern const s32 lbl_8020BFD0[];
extern XObjActorPapa::StateFunc lbl_8022D824;
void fn_8012BB5C(XObjActorPapa* papa);
}

namespace {
const u64 DRAW_OBJECT        = 0x10000ULL;
const u64 SCRIPTED_ANIMATION = 0x0008000000000000ULL;
const u32 CARRY_CHIBI        = 0x100U;
const u32 CHIBI_CARRIED      = 0x40000000U;
const u32 CHIBI_ON_FOOT      = 0x20000007U;

void SelectProp(XObjActorPapa* papa, s32 kind)
{
	fn_8012BB5C(papa);

	s32 poolIndex, count;
	u32 propFlag;
	switch (kind) {
	case 0x1F4:
		poolIndex = 19;
		count     = 288;
		propFlag  = 1;
		break;
	case 0x360:
		poolIndex = 19;
		count     = 288;
		propFlag  = 2;
		break;
	case 0x1D3:
		poolIndex = 7;
		count     = 15;
		propFlag  = 4;
		break;
	case 0x375:
		poolIndex = 5;
		count     = 64;
		propFlag  = 8;
		break;
	case 0x3FA:
		poolIndex = 19;
		count     = 288;
		propFlag  = 0x10;
		break;
	case 0x401:
		poolIndex = 19;
		count     = 288;
		propFlag  = 0x20;
		break;
	default:
		if (papa->_A84 != NULL) {
			HSD_JObjClearMtxFlags(papa->_A84->mJObj);
			papa->_A84 = NULL;
		}
		return;
	}

	const XObjPool& pool = lbl_8025C400.mPools[poolIndex];
	for (s32 i = 0; i < count; ++i) {
		XObj* prop = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
		if (prop->GetKind() == kind) {
			prop->mStatus.mFlags |= DRAW_OBJECT;
			papa->_A84 = prop;
			papa->_C8C.mFlags |= propFlag;
		}
	}
}
} // namespace

// XObjActorPapa::vf158
/**
 * @note Address: 0x8012BDE4
 * @note Size: 0x9BC (US)
 */
extern "C" void fn_8012BDE4(XObjActorPapa* papa)
{
	CGame& game = lbl_8025C400;
	if (papa->mActorStatus.mFlags & 0x400) {
		papa->mActorStatus.mFlags &= ~0x400U;
		papa->_AB0 = 0.0f;
	}
	if (papa->mActorStatus.mFlags & 2) {
		papa->mActorStatus.mFlags &= ~2U;
		fn_8001E904(reinterpret_cast<CSound*>(&game.mSound), 0xB7 + rand() % 10, 255);
	}

	s32 argument = papa->mCmd[1];
	switch (papa->mCmd[0]) {
	case 2:
		SelectProp(papa, argument);
		break;
	case 3:
		if (argument == 1) {
			papa->mActorStatus.mFlags |= CARRY_CHIBI;
			game.mPlayer->_980.mFlags = CHIBI_CARRIED;
			game.mPlayer->mPadReset   = FALSE;
			game.mPlayer->SetAnim(1, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		} else {
			papa->mActorStatus.mFlags &= ~CARRY_CHIBI;
			CJObj joint;
			joint.Attach(FindJointByPath(papa->mJObj, lbl_8020BFD0, 6));
			Vec position;
			HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &position);
			position.y = papa->mMoveTranslate.y;
			game.mPlayer->SetPos(position, 0);
			game.mPlayer->_980.mFlags = CHIBI_ON_FOOT;
			game.mPlayer->mPadReset   = TRUE;
		}
		break;
	case 4:
		fn_800242A8(reinterpret_cast<CScrnQuake*>(game.mQuake), papa->mCmd[1], papa->mCmd[2], papa->mCmd[3], 0.0f, 0.0f, 0.0f,
		            papa->mCmd[4] / 100.0f);
		break;
	case 5: {
		HSD_AnimJoint* joint       = papa->vfF0(argument);
		HSD_MatAnimJoint* material = papa->vfF4(papa->mCmd[2]);
		HSD_ShapeAnimJoint* shape  = papa->vfF8(argument);
		papa->SetAnim(0, TRUE, joint, material, shape, 0.0f, 1.0f, 1.0f, 10.0f);
		papa->mStatus.mFlags |= SCRIPTED_ANIMATION;
		break;
	}
	case 6:
		papa->_A4C   = argument;
		papa->mState = lbl_8022D824;
		fn_8010706C(papa);
		break;
	case 7:
		papa->_A4C = -1;
		if (papa->_A50 != NULL)
			papa->_A50->Release();
		break;
	case 8:
		papa->mShowModelJoint = argument == 1;
		break;
	default:
		return;
	}
	papa->mCmd[0] = 0;
}
