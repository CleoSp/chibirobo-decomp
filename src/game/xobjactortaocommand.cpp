#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cprimitive.h"
#include "game/gmath.h"
#include "game/stagedata.h"
#include "game/xchr.h"
#include "game/xobjs.h"

extern "C" {
extern const s32 lbl_8020C204[6];
extern XObjActorTao::StateFunc lbl_8022DA6C;
CVec fn_800621E0(XObj* object);
void fn_8012EFF4(XObjActorTao* tao);
}

namespace {
const u64 DRAW_OBJECT        = 0x10000ULL;
const u64 MODEL_READ_PENDING = 0x0040000000000000ULL;

inline XObj* FindEventObject(CGame& game, s16 id)
{
	return game._5D080 != NULL ? fn_8007F570(&game._5D080, id) : NULL;
}

void ShowCarriedObjects(XObjActorTao* tao, XObjPool& pool, s32 count, s32 kind, u32 flag)
{
	for (s32 i = 0; i < count; ++i) {
		XObj* object = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
		if (object->GetKind() == kind) {
			tao->_A84 = object;
			object->mStatus.mFlags |= DRAW_OBJECT;
			tao->_C8C.mFlags |= flag;
		}
	}
}
} // namespace

// XObjActorTao::vf124
/**
 * @note Address: 0x8012CA98
 * @note Size: 0x770 (US)
 */
extern "C" s32 fn_8012CA98(XObjActorTao* tao, s32 count, s32* command)
{
	fn_801070A4(tao, count, command);
	if (count == 0)
		return -1;

	CGame& game = lbl_8025C400;
	switch (command[0]) {
	case 1:
		switch (command[1]) {
		case 0:
			fn_8010771C(tao, 5.0f * DEG2RAD);
			break;
		case 1:
			SetActorLookAtPosition(tao, &game.mPlayer->mMoveTranslate, 5.0f * DEG2RAD);
			break;
		case 2:
			if (FindEventObject(game, command[2]) != NULL)
				SetActorLookTarget(tao, &FindEventObject(game, command[2])->mMoveTranslate, DEG2RAD * command[3]);
			break;
		case 3:
			fn_801076DC(tao, DEG2RAD * command[2], DEG2RAD * command[3]);
			break;
		}
		break;
	case 2:
		fn_8012EFF4(tao);
		switch (command[1]) {
		case 0x102:
			ShowCarriedObjects(tao, game.mPools[5], 64, command[1], 2);
			break;
		case 0x159:
			ShowCarriedObjects(tao, game.mPools[7], 15, command[1], 1);
			break;
		case 0xF8: {
			// The script selects the zero-based occurrence of this prop.
			tao->mCmd[2]   = command[2];
			XObjPool& pool = game.mPools[13];
			s32 occurrence = 0;
			for (s32 i = 0; i < 21; ++i) {
				XObj* object = reinterpret_cast<XObj*>(pool.mObjects + i * pool.mStride);
				if (object->GetKind() == command[1] && occurrence++ == tao->mCmd[2]) {
					object->mStatus.mFlags |= DRAW_OBJECT;
					tao->_A84 = object;
					tao->_C8C.mFlags |= 4;
					break;
				}
			}
			break;
		}
		case 0x2A3:
			ShowCarriedObjects(tao, game.mPools[19], 288, command[1], 8);
			break;
		case 0x46F:
			ShowCarriedObjects(tao, game.mPools[19], 288, command[1], 0x20);
			break;
		default:
			if (tao->_A84 != NULL) {
				HSD_JObjClearMtxFlags(tao->_A84->mJObj);
				tao->_A84 = NULL;
			}
			break;
		}
		break;
	case 3:
		tao->_A4C   = command[1];
		tao->mState = lbl_8022DA6C;
		fn_8010706C(tao);
		tao->mCmd[0] = 0;
		break;
	case 4:
		tao->_A4C = -1;
		if (tao->_A50 != NULL)
			tao->_A50->Release();
		tao->mCmd[0] = 0;
		break;
	case 5:
		if (command[1] == 0) {
			tao->mDefaultPropState     = XObjActorTao::DEFAULT_PROP_OFF;
			tao->mDefaultPropPlacement = -1;
			if (tao->mDefaultProp != NULL)
				tao->mDefaultProp->Release();
		} else {
			tao->mDefaultPropPlacement = 0x82;
			tao->mDefaultPropState     = XObjActorTao::DEFAULT_PROP_LOAD;
		}
		tao->mCmd[0] = 0;
		break;
	default:
		if (count > 0) {
			tao->mCmd[0] = command[0];
			tao->mCmd[1] = count >= 2 ? command[1] : 0;
			// The event interpreter supplies the fixed argument block.
			for (s32 i = 2; i < 10; ++i)
				tao->mCmd[i] = command[i];
		}
		break;
	}
	return 0;
}

// State callback installed by Tao's scripted attachment command.
/**
 * @note Address: 0x8012D208
 * @note Size: 0x664 (US)
 */
extern "C" void fn_8012D208(XObjActorTao* tao, u32)
{
	CGame& game = lbl_8025C400;
	switch (tao->_990) {
	case 0:
		if (tao->_A50 != NULL)
			tao->_A50->Release();
		if (tao->_A4C >= 0) {
			CoordInfo placement(fn_8006EDB4(tao->_A4C));
			tao->_A50 = fn_80132698(reinterpret_cast<UnkXObjList*>(game._9694), &placement, 0, TRUE);
		} else {
			tao->_A50 = NULL;
		}
		++tao->_990;
		// fall through
	case 1:
		if (tao->_A50 != NULL) {
			if (tao->_A50->mStatus.mFlags & MODEL_READ_PENDING)
				return;
			game.mStatus.mFlags |= 0x1000ULL;
		}
		++tao->_990;
		// fall through
	case 2: {
		if (tao->_A4C < 0 || tao->_A50 == NULL)
			return;

		tao->_A50->SetScale(1.0f, 1.0f, 1.0f, 0);
		HSD_JObj* mount    = FindJointByPath(tao->mJObj, lbl_8020C204, 6);
		const Vec position = GetJointPosition(mount);
		tao->_A50->SetPos(position.x, HSD_JObjGetTranslationY(tao->mJObj), position.z, 0);

		PSMTXCopy(HSD_JObjGetMtxPtr(mount), tao->mPropMountMtx);
		Vec jointScale;
		HSD_MtxGetScale(tao->mPropMountMtx, &jointScale);
		const CVec propScale = fn_800621E0(tao->_A50);
		Mtx scale, offset, pose;
		PSMTXScale(scale, propScale.x / jointScale.x, propScale.y / jointScale.y, propScale.z / jointScale.z);
		PSMTXConcat(tao->mPropMountMtx, scale, pose);
		PSMTXTrans(offset, 0.0f, -10.0f, 0.0f);
		PSMTXConcat(pose, offset, pose);
		HSD_JObjCopyMtx(tao->_A50->mJObj, pose);
		tao->_A50->mStatus.mFlags &= ~0x0200000000000000ULL;
		break;
	}
	}
}
