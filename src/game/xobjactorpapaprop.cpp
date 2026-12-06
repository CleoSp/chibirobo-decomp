#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/cprimitive.h"
#include "game/gmath.h"
#include "game/stagedata.h"
#include "game/xobjs.h"

extern "C" {
extern const s32 lbl_8020C0C8[6];
bool fn_8011566C(XObjActor* actor);
CVec fn_800621E0(XObj* object);
}

namespace {
const u64 OBJECT_IN_USE      = 1ULL;
const u64 MODEL_READ_PENDING = 0x0040000000000000ULL;
const u64 USE_OBJECT_FLOORS  = 0x0200000000000000ULL;
const u32 ACTOR_BUSY         = 0x2000;

bool CanLoadProp(CGame& game)
{
	XObjActorTao* tao = reinterpret_cast<XObjActorTao*>(game.mPools[11].mObjects);
	if ((tao->mStatus.mFlags & OBJECT_IN_USE) && !tao->IsFree())
		return false;

	const XObjPool& toys = game.mPools[7];
	for (s32 i = 0; i < 15; ++i) {
		XObjActorToy* toy = reinterpret_cast<XObjActorToy*>(toys.mObjects + i * toys.mStride);
		if (toy->GetKind() == 0x159) {
			if (!(toy->mStatus.mFlags & OBJECT_IN_USE))
				break;
			if (!fn_8011566C(toy))
				return false;
		}
	}
	return true;
}
} // namespace

// Member callback used by the prop load command.
/**
 * @note Address: 0x8012976C
 * @note Size: 0x76C (US)
 */
extern "C" void fn_8012976C(XObjActorPapa* papa, u32 frames)
{
	CGame& game = lbl_8025C400;
	switch (papa->_990) {
	case 0:
		if (!CanLoadProp(game))
			return;
		if (papa->_A50 != NULL)
			papa->_A50->Release();
		if (papa->_A4C >= 0) {
			CoordInfo placement(fn_8006EDB4(papa->_A4C));
			papa->_A50 = fn_80132698(reinterpret_cast<UnkXObjList*>(game._9694), &placement, 0, TRUE);
		} else {
			papa->_A50 = NULL;
		}
		papa->mActorStatus.mFlags |= ACTOR_BUSY;
		++papa->_990;
		// fall through
	case 1:
		if (papa->_A50 != NULL) {
			if (papa->_A50->mStatus.mFlags & MODEL_READ_PENDING)
				return;
			game.mStatus.mFlags |= 0x1000ULL;
		}
		++papa->_990;
		// fall through
	case 2:
		if (papa->_A4C >= 0 && papa->_A50 != NULL) {
			papa->_A50->SetScale(1.0f, 1.0f, 1.0f, 0);
			CJObj joint;
			joint.Attach(FindJointByPath(papa->mJObj, lbl_8020C0C8, 6));
			Vec position;
			HSD_MtxGetTranslate(HSD_JObjGetMtxPtr(joint.mJObj), &position);
			papa->_A50->SetPos(position.x, position.y + 2.0f, position.z, 0);
			PSMTXCopy(HSD_JObjGetMtxPtr(joint.mJObj), papa->mAttachedPropMtx);

			Vec jointScale;
			HSD_MtxGetScale(papa->mAttachedPropMtx, &jointScale);
			const CVec propScale = fn_800621E0(papa->_A50);
			Mtx transform, pose;
			PSMTXScale(transform, propScale.x / jointScale.x, propScale.y / jointScale.y, propScale.z / jointScale.z);
			PSMTXConcat(papa->mAttachedPropMtx, transform, pose);
			PSMTXRotRad(transform, 'z', HALF_PI);
			PSMTXConcat(pose, transform, pose);
			PSMTXTrans(transform, -5.5f, 3.5f, 0.0f);
			PSMTXConcat(pose, transform, pose);
			HSD_JObjCopyMtx(papa->_A50->mJObj, pose);
			papa->_A50->mStatus.mFlags &= ~USE_OBJECT_FLOORS;
		}
		papa->mActorStatus.mFlags &= ~ACTOR_BUSY;
		break;
	}
}
