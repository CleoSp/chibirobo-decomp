#include "game/xobjactor.h"
#include "game/xobjs.h"
#include "game/cgame.h"

extern "C" {
void UpdateTonpy(XObjActorToy* object, u32 frames);
void UpdateHockJoints(XObjActorToy* object, u32 frames);
void UpdateFafaJointVisibility(XObjActorToy* object, u32 frames);
void UpdateBBJointScale(XObjActorToy* object, u32 frames);
void UpdateFunkyFJointScale(XObjActorToy* object, u32 frames);
void fn_8011A390(XObjActorToy* object, u32 frames);
void fn_8011A050(XObjActorToy* object, u32 frames);
void fn_80119C24(XObjActorToy* object, u32 frames);
void fn_80119774(XObjActorToy* object, u32 frames);
}

/**
 * @note Address: 0x8011F29C
 * @note Size: 0x220
 */
extern "C" void fn_8011F29C(XObjActorToy* object, u32 frames)
{
	fn_80107750(object, frames);
	switch (object->GetKind()) {
	case 0xF:
		UpdateTonpy(object, frames);
		break;
	case 0x6F:
		UpdateHockJoints(object, frames);
		break;
	case 0x110:
		break;
	case 0x117:
		UpdateFafaJointVisibility(object, frames);
		break;
	case 0x156:
		if (object->_2098.mFlags & 1) {
			for (s32 i = 0; i < 15; ++i) {
				u32 stride   = lbl_8025C400.mPools[7].mStride;
				u8* pool     = lbl_8025C400.mPools[7].mObjects;
				XObj* target = (XObj*)(pool + (u32)i * stride);
				if (target->GetKind() == 0x157) {
					Vec position             = target->mMoveTranslate;
					object->mMoveTranslate.x = position.x;
					object->mMoveTranslate.y = position.y;
					object->mMoveTranslate.z = position.z;
				}
			}
		}
		break;
	case 0x158:
		break;
	case 0x159:
		UpdateBBJointScale(object, frames);
		break;
	case 0x16C:
	case 0x1D3:
		break;
	case 0x1FB:
		UpdateFunkyFJointScale(object, frames);
		break;
	case 0x1FC:
		fn_8011A390(object, frames);
		break;
	case 0x25E:
		fn_80119774(object, frames);
		break;
	case 0x26C:
	case 0x485:
		fn_8011A050(object, frames);
		break;
	case 0x26D:
		fn_80119C24(object, frames);
		break;
	}
}
