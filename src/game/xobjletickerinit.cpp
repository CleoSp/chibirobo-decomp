#include "game/xobjleticker.h"

/**
 * @note Address: 0x800E6410
 * @note Size: 0x98
 */
extern "C" void fn_800E6410(XObjLeticker* leticker)
{
	fn_800928E8(leticker);
	leticker->mLinkedCount        = 0;
	leticker->mFunc               = NULL;
	leticker->mCurrentLevel       = 0;
	leticker->mElapsedFrames      = 0;
	leticker->mTravel             = 0.0f;
	leticker->mHeight             = 0.0f;
	leticker->mPtcl               = 1;
	leticker->mCrankActive        = 0;
	leticker->mTurnFrames         = 0;
	leticker->mState              = 0;
	leticker->mHeading            = 0.0f;
	leticker->mStackFloors[0].mId = -1;
	leticker->mStackFloors[1].mId = -1;
	leticker->mSfx.mEvents        = lbl_8022A034.mSounds;
}
