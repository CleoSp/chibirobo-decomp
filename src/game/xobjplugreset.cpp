#include "game/xobjattachment.h"
#include "game/cgame.h"
#include "game/cjobjinlineattach.h"
#include "game/xchr.h"

extern "C" const s32 lbl_80660238; // first child of the plug model

// XObjPlug::vf98
/**
 * @note Address: 0x800D9518
 * @note Size: 0x53C (US)
 */
extern "C" void fn_800D9518(XObjPlug* plug)
{
	fn_800928E8(plug);
	plug->_D3C = 0;
	if (plug->mStatus.mFlags & 1) {
		const Vec position = lbl_8025C400.mPlayer->mMoveTranslate;
		fn_800DB810(&plug->mCord, position.x, position.y, position.z);
		CJObj joint(FindJointByPath(plug->mJObj, &lbl_80660238, 1));
		joint.SetRotationX(0.0f, FALSE);
		joint.SetRotationZ(0.0f, FALSE);
	}

	fn_800DB7D8(&plug->mCord, 0, &plug->mPlayerAnchor);
	fn_800DB7D8(&plug->mCord, 1, NULL);
	fn_800DB7D8(&plug->mCord, 2, NULL);
	plug->mUsePlugAnchors = FALSE;
	plug->mWire.vf98();
	plug->mWire.mLoosePlugEffect = -1;
}
