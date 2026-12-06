#ifndef _GAME_XOBJSPIDERBOSS_H
#define _GAME_XOBJSPIDERBOSS_H

#include "game/xobjspider.h"
#include "game/csound.h"

// the big spider, npc_spider_3. class name from RTTI and the vtable at 0x8022BC18, the units
// from 0x80100264 to 0x80106A14. offsets are usa, everything past XObj sits 0x10 lower in japan

class XObjChr;

// Retail's contiguous boss constants include three known seven-step joint
// paths, a block of six unreferenced zero words, and the patrol positions.
struct SpiderBossEncounterData {
	s32 mHeldPlayerJoint[7];
	s32 mUnreferenced[6];
	s32 mGrabWindupJoint[7];
	s32 mGrabAttackJoint[7];
	Vec mPatrolPositions[25];
	Vec mDustInitialScale;
	Vec mDustInitialAngles;
	Vec mDustRepeatScale;
	Vec mDustRepeatAngles;
};

STATIC_ASSERT(sizeof(SpiderBossEncounterData) == 0x1C8);

class XObjSpiderBoss : public XObj {
public:
	typedef void (XObjSpiderBoss::*StateFunc)(u32 frames);

	enum Flag {
		PULL_PLAYER         = 0x200,
		CONTACT_ATTACK      = 0x1000,
		INVULNERABLE        = 0x8000,
		HOLD_PLAYER         = 0x20000,
		OWNS_DRAIN_FLASH    = 0x1000000,
		FROZEN              = 0x02000000,
		UPDATE_MODEL_MOUNTS = 0x20000000,
	};

	// _00-_980 = XObj
	f32 mHeading;                     // _980
	f32 mSpeed;                       // _984
	f32 mTargetRotY;                  // _988
	f32 mRotSpeed;                    // _98C
	u8 _990[0x994 - 0x990];           // _990
	f32 _994;                         // _994
	f32 mRadius;                      // _998
	f32 mSpeedY;                      // _99C
	f32 _9A0;                         // _9A0
	f32 _9A4;                         // _9A4
	s32 mState;                       // _9A8, an index into lbl_8022BB7C
	s32 mStep;                        // _9AC
	s32 mTimer;                       // _9B0
	CStatus mSpiderStatus;            // _9B4, 1 hit, 2 knocked over, 8 airborne, 0x2000000 frozen
	s32 mPrevState;                   // _9BC
	s32 mAttackTimer;                 // _9C0
	f32 _9C4;                         // _9C4
	f32 _9C8;                         // _9C8
	Vec mHitPos;                      // _9CC
	Vec mBasePos;                     // _9D8
	f32 mHitStrength;                 // _9E4
	s32 mHitPoints;                   // _9E8
	s32 mInitialHitPoints;            // _9EC
	Vec mPatrolTarget;                // _9F0
	Vec mAreaPos;                     // _9FC, corner of the area it walks in
	f32 mAreaWidth;                   // _A08
	f32 mAreaDepth;                   // _A0C
	Vec mTargetPos;                   // _A10
	f32 _A1C;                         // _A1C
	u32 mLastPatrolSelection;         // _A20
	s32 mAltAnimId;                   // _A24, the anim the sounds follow while 0x40000000 is set
	s32 mGrabProtectionTimer;         // _A28
	s32 mEvtArgs[6];                  // _A2C
	u32 _A44;                         // _A44
	f32 _A48;                         // _A48
	f32 mStrugglePower;               // _A4C
	s32 mBatteryDrainTimer;           // _A50
	f32 mGripStrength;                // _A54
	Vec _A58;                         // _A58
	s32 mSuctionChargeFrames;         // _A64, frames spent tracking before windup
	s32 mBlinkState;                  // _A68
	s32 mBlinkTimer;                  // _A6C
	u8 _A70[0xA95 - 0xA70];           // _A70
	u8 mPatrolDustActive;             // _A95
	u8 _A96[0xA98 - 0xA96];           // _A96
	AnimSfx mAnimSfx;                 // _A98
	SpiderModelMount mModelMounts[8]; // _AA8

	void SetState(s32 state)
	{
		mStep      = 0;
		mTimer     = 0;
		mPrevState = mState;
		mState     = state;
	}

	void ReleasePlayer(XObjChr* player);

	XObjSpiderBoss();

	virtual ~XObjSpiderBoss();                             // _08
	virtual void vf90(u32 id);                             // _90
	virtual void vf94();                                   // _94
	virtual void vf98();                                   // _98
	virtual BOOL vf9C(const CoordInfo& info);              // _9C
	virtual void vfA4(u32 frames);                         // _A4
	virtual void vfAC();                                   // _AC
	virtual void vfB8();                                   // _B8
	virtual void vfBC(const Vec* origin, f32 opacity);     // _BC
	virtual void vfC0();                                   // _C0
	virtual void vfC8();                                   // _C8
	virtual void vfCC();                                   // _CC
	virtual s32 vf100(s32 unused, s32 value);              // _100
	virtual s32 vf124(s32 count, s32* args);               // _124
	virtual void vf138(const Vec& position, f32 strength); // _138
	virtual void vf148();                                  // _148, anim sounds
};

extern "C" {
extern const SpiderBossEncounterData lbl_8020AFC0;

XObjSpiderBoss* fn_80100264(XObjSpiderBoss* spider, s32 flags);
void fn_80103F54(XObjSpiderBoss* spider, u32 frames);
void fn_8010473C(XObjSpiderBoss* spider, u32 frames);
s32 fn_8010535C(XObjSpiderBoss* spider, s32 count, s32* args);
void fn_80106088(XObjSpiderBoss* spider);

// the states, copied from lbl_8022BB40 at startup
extern XObjSpiderBoss::StateFunc lbl_8022BB7C[5];
}

#endif
