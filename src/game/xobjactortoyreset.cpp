#include "game/xobjactor.h"
#include "game/gmath.h"

#if defined(VERSION_JP)
#define TOY_INITIAL_STATE lbl_8022C5CC
#else
#define TOY_INITIAL_STATE lbl_8022CFA4
#endif

extern "C" XObjActorToy::StateFunc TOY_INITIAL_STATE;

// XObjActorToy::ResetActorState
extern "C" void fn_80121B08(XObjActorToy* toy)
{
	toy->mActorStatus.mFlags = 0;
	toy->_2098.mFlags        = 0;
	toy->_C84.mFlags         = 0;
	toy->_980                = 0.0f;
	toy->_984                = 0.0f;
	toy->_988                = 0.0f;
	toy->mState              = TOY_INITIAL_STATE;
	fn_8010706C(toy);

	const UnkStageObj& placement = *toy->mCoord._00;
	toy->mMoveTranslate.x        = placement.mPos[0] / 100.0f;
	toy->mMoveTranslate.y        = placement.mPos[1] / 100.0f;
	toy->mMoveTranslate.z        = placement.mPos[2] / 100.0f;
	toy->SetPos(toy->mMoveTranslate, 0);

	for (s32 i = 0; i < ARRAY_SIZE(toy->mAttachments); ++i) {
		XObjActorToy::Attachment& attachment = toy->mAttachments[i];
		attachment.mPlacementIndex           = -1;
		attachment.mState                    = XObjActorToy::Attachment::EMPTY;
		attachment.mObject                   = NULL;
	}

	switch (toy->GetKind()) {
	case 0xF:
		toy->_2098.mFlags |= 1;
		break;
	case 0x117:
		toy->_2098.mFlags &= ~8U;
		break;
	case 0x156:
	case 0x157:
	case 0x16C:
		toy->_980 = DEG2RAD * toy->mCoord._00->_10[1];
		break;
	}

	toy->mPendingMotion.Set(0.0f, 0.0f, 0.0f);
	toy->_1FA4 = 0;
}
