#include "game/xobjspidersmall.h"
#include "game/cgame.h"

extern "C" {
extern u32 lbl_8065B2C8;
}

/**
 * @note Address: 0x800FFB00
 * @note Size: 0x2E0
 */
extern "C" void fn_800FFB00(XObjSpiderSmall* spider)
{
	spider->mHeading             = 0.0f;
	spider->mSpeed               = 0.0f;
	spider->_988                 = 0.0f;
	spider->mTurnSpeed           = 0.1f;
	spider->mHeightStep          = 0.0f;
	spider->mTransferScale       = 0.0f;
	spider->mTargetScale         = 0.0f;
	spider->mState               = 0;
	spider->mPrevState           = 0;
	spider->mStep                = 0;
	spider->mTimer               = 0;
	spider->mSpiderStatus.mFlags = 0;
	spider->_9C0                 = 0;
	spider->_9C4                 = 1.0f;
	spider->_9C8                 = 1.0f;
	{
		Vec zero          = { 0.0f, 0.0f, 0.0f };
		spider->mHitPos.x = zero.x;
		spider->mHitPos.y = zero.y;
		spider->mHitPos.z = zero.z;
	}
	{
		Vec zero        = { 0.0f, 0.0f, 0.0f };
		spider->mHome.x = zero.x;
		spider->mHome.y = zero.y;
		spider->mHome.z = zero.z;
	}
	{
		Vec zero       = { 0.0f, 0.0f, 0.0f };
		spider->_9F0.x = zero.x;
		spider->_9F0.y = zero.y;
		spider->_9F0.z = zero.z;
	}
	{
		Vec zero                  = { 0.0f, 0.0f, 0.0f };
		spider->mSteeringTarget.x = zero.x;
		spider->mSteeringTarget.y = zero.y;
		spider->mSteeringTarget.z = zero.z;
	}
	spider->mHitStrength      = 0.0f;
	spider->mInitialHitPoints = 3;
	spider->mHitPoints        = spider->mInitialHitPoints;
	spider->mEvtArgs[0]       = 0;
	spider->mEvtArgs[1]       = 0;
	spider->_A48              = 0;
	spider->_994              = 1.0f;
	spider->mStatus.mFlags |= 8ULL;
	spider->mStatus.mFlags |= 0x10000000ULL;
	spider->mFx.mPos.x         = 0.0f;
	spider->mFx.mPos.y         = 0.0f;
	spider->mFx.mPos.z         = 0.0f;
	spider->mFx._10.x          = 0.0f;
	spider->mFx._10.y          = 0.0f;
	spider->mFx._10.z          = 0.0f;
	spider->mFx.mRotY          = 0.0f;
	spider->mFx._24            = 0.0f;
	spider->mFx.mState         = 0;
	spider->mFx._2C            = 0;
	spider->mFx.mStatus.mFlags = 0;
	spider->mRadius            = 16.0f;
	if (spider->_258 == 0) {
		fn_800EA99C(&lbl_8065B2C8);
		lbl_8065B2CC.mFramesLeft = 0;
		lbl_8065B2CC.mUpdates    = 0;
		lbl_8065B2D4             = 0;
		lbl_8065B2D8             = 0;
	}
	spider->mFxModel         = NULL;
	spider->mFxIndex         = 255;
	spider->mGripAngleOffset = 0.0f;
	spider->mShakeStrength   = 0.0f;
	spider->_A94             = 0;
	spider->mGripStrength    = 0.0f;
	{
		Vec zero              = { 0.0f, 0.0f, 0.0f };
		spider->mGripOffset.x = zero.x;
		spider->mGripOffset.y = zero.y;
		spider->mGripOffset.z = zero.z;
	}
	{
		Vec zero           = { 0.0f, 0.0f, 0.0f };
		spider->mAreaPos.x = zero.x;
		spider->mAreaPos.y = zero.y;
		spider->mAreaPos.z = zero.z;
	}
	spider->mAreaWidth = 0.0f;
	spider->mAreaDepth = 0.0f;
	{
		Vec zero             = { 0.0f, 0.0f, 0.0f };
		spider->mTargetPos.x = zero.x;
		spider->mTargetPos.y = zero.y;
		spider->mTargetPos.z = zero.z;
	}
	spider->mTargetRadius = 0.0f;
	spider->vf12C(1, 0, 0, 0, 0.0f);
	spider->mPlayerGraceTimer = 0;
	spider->mTransferAttempts = 0;
	spider->mMusicState       = 0;
	spider->_AA8              = 0;
}

/**
 * @note Address: 0x800FFDE0
 * @note Size: 0xDC
 */
extern "C" void fn_800FFDE0(XObjSpiderSmall* spider)
{
	spider->mStage = -1;
	fn_800FFB00(spider);
	spider->mStep      = 0;
	spider->mTimer     = 0;
	spider->mPrevState = spider->mState;
	spider->mState     = 0;
	spider->mSpiderStatus.mFlags |= 0x04000000;
	spider->mPreviousTrack = -1;
	spider->_AB4           = -1;
	if (spider->_258 == 0) {
		for (s32 i = 0; i < 39; ++i) {
			for (s32 j = 0; j < 16; ++j) {
				lbl_8037E97C[i][j].mFlags = 0;
			}
		}
	}
	spider->mTimeMode = lbl_8025C400.mTimeState.mMode;
}

/**
 * @note Address: 0x800FFEBC
 * @note Size: 0xE4
 */
extern "C" void fn_800FFEBC(XObjSpiderSmall* spider, u32 id)
{
	fn_800929C4(spider, id);
	spider->mStage = -1;
	fn_800FFB00(spider);
	spider->mStep      = 0;
	spider->mTimer     = 0;
	spider->mPrevState = spider->mState;
	spider->mState     = 0;
	spider->mSpiderStatus.mFlags |= 0x04000000;
	spider->mPreviousTrack = -1;
	spider->_AB4           = -1;
	if (spider->_258 == 0) {
		for (s32 i = 0; i < 39; ++i) {
			for (s32 j = 0; j < 16; ++j) {
				lbl_8037E97C[i][j].mFlags = 0;
			}
		}
	}
	spider->mTimeMode = lbl_8025C400.mTimeState.mMode;
}
