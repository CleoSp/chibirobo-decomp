#include "game/evtqueue.h"
#include "game/xobj.h"

struct Unk80192214;
extern "C" void fn_80192214(Unk80192214* stack, s32 capacity);

static inline void ClearQueue()
{
	lbl_80369A3C.mRead = 0;
	for (u32 i = 0; i < 128; ++i)
		lbl_80369A3C.mScript[i] = NULL;
}

static inline void ClearTimers()
{
	for (u32 i = 0; i < 10; ++i) {
		gEventTimers.mFrames[i] = 0;
		gEventTimers.mValue[i]  = 0;
	}
}

/**
 * @note Address: 0x8007F194
 * @note Size: 0x3DC
 */
extern "C" void fn_8007F194(CEvt* evt, u8* context, void* owner)
{
	evt->mOwner = (u32)owner;
	evt->mMsg   = reinterpret_cast<CMsg*>(context);
	if (evt->mOwner == 0) {
		for (u32 i = 0; i < 128; ++i)
			lbl_8036781C[i] = 0;
		for (u32 i = 0; i < 2048; ++i)
			lbl_80367A2C[i] = 0;
		ClearQueue();
		ClearTimers();
		fn_800929C4(&lbl_8036A0B0, 0);
	}
	fn_80192214((Unk80192214*)&evt->mReturnStack, 32);
	fn_80192214((Unk80192214*)&evt->mFrameStack, 64);
	fn_80192214((Unk80192214*)&evt->mValues, 128);
	evt->mCameraMemento = NULL;
	evt->mScript        = NULL;
	evt->_18            = 0;
	evt->_1C            = 0;
	evt->_20            = 0;
	evt->mReturnDepth   = 0;
	evt->mFrameDepth    = 0;
	evt->mValues.count  = 0;
	if (evt->mOwner == 0) {
		ClearTimers();
		ClearQueue();
		lbl_802247B0.mCount = 0;
	}
	evt->mResult   = 0;
	evt->_14       = 0;
	evt->mMsgState = 0;
	evt->mUseValue = -1;
	evt->mHitValue = -1;
}
