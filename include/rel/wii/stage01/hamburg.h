#ifndef REL_WII_STAGE01_HAMBURG_H
#define REL_WII_STAGE01_HAMBURG_H

#include "game/wii/xobj.h"
#include "game/wii/ceffect.h"

struct HamDish;

struct HamObj {
	typedef void (HamObj::*StateFunc)();

	void SetState(StateFunc func)
	{
		mState     = func;
		mStateTime = 0;
	}
	void StateFlip();
	void StateSlide();
	void StatePutDown();
	void StateStackLand();

	f32 GetStackHeight();

	void SetRot(f32 rot)
	{
		mRotZ = rot;
		mActor->SetRotationZ(mRotZ);
	}

	void StartSlide(f32 distance, f32 speed, f32 angle)
	{
		if (mState != &HamObj::StateFlip) {
			mMoveAngle     = angle;
			mSlideDistance = distance;
			mMoveSpeed     = speed;
			SetState(&HamObj::StateSlide);
		}
	}

	HamObj* mAbove;
	XObj* mActor;
	s32 mId;
	s32 mType;
	f32 mRotZ;
	f32 mFlipFrames;
	f32 mMoveAngle;
	f32 mSlideDistance;
	f32 mMoveSpeed;
	s32 mSide;
	s32 mYakiTime[2];
	s32 mStackLevel;
	HamDish* mDish;
	u8 mSpawned;
	u8 _39[3];
	EffectInstance* mYakiEffect;
	StateFunc mState;
	s32 mStateTime;
};

struct HamDish {
	XObj* mActor;
	s32 mId;
	HamObj* mObjs[4];
};

extern "C" {
void SetYakiRates(const u8* data);
void ResetYakiRates(void);
void PlayYakiSound(void);
s32 CheckYakiResult(void);

void InitHamburg(void);
void ExitHamburg(void);
void UpdateHamObjs(u32 arg);

void HamObj_StartFlip(HamObj* slot, u32 frames);
void HamObj_StartSlide(HamObj* slot, f32 distance, f32 speed, f32 angle);
void HamObj_SetRot(HamObj* slot, f32 rot);
void HamObj_Respawn(HamObj* slot);
void HamObj_StartPutDown(HamObj* slot);

HamObj* FindHamObj(s32 id);
HamObj* FindHamObjByActor(XObj* actor);
HamObj* FindFacingHamburg(void);
HamObj* FindFreeHamObj(void);
HamObj* RegisterHamObj(s32 id);

HamDish* FindHamDish(s32 id);
HamDish* RegisterHamDish(s32 id);
s32 CountHamDishObjs(HamDish* group);
s32 PutHeldHamObjOnDish(s32 id);

void AddTempActor(s32 id);
void ClearTempActors(void);

void fn_80170EE4(const u8* data);
}

#endif
