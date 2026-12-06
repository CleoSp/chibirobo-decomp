#ifndef _GAME_XOBJSPIDER_H
#define _GAME_XOBJSPIDER_H

#include "game/xobj.h"
#include "game/csound.h"

extern "C" void PSMTXTrans(Mtx matrix, f32 x, f32 y, f32 z);

// a carried model, drawn with the object 0x13C model the spider claimed a slot for
struct CarryInfo {
	enum Phase {
		IDLE,
		START,
		PLAY,
		FINISH,
	};
	enum Flag {
		DRAW_MODEL  = 1,
		INTERRUPTED = 2,
	};

	CVec mPos;      // _00
	CVec _10;       // _10
	f32 mAngle;     // _20
	f32 _24;        // _24
	s32 mPhase;     // _28, carried model animation phase
	u32 _2C;        // _2C
	CStatus mFlags; // _30, 1 drawn
	XObj* mObject;  // _38, borrowed Spydor attachment or claimed slot object
};
STATIC_ASSERT(sizeof(CarryInfo) == 0x3C);

struct SpiderModelMount {
	HSD_JObj* mJoint;
	XObj* mObject;
	Mtx mTransform;

	void UpdateTransform()
	{
		const Vec& offset = mObject->mMoveTranslate;
		Mtx translation;
		PSMTXTrans(translation, offset.x, offset.y, offset.z);
		PSMTXConcat(HSD_JObjGetMtxPtr(mJoint), translation, mTransform);
		HSD_JObjCopyMtx(mObject->mJObj, mTransform);
	}
};
STATIC_ASSERT(sizeof(SpiderModelMount) == 0x38);

// The offsets shown are for US. PAL has an extra animation frame and four bytes at the end.
class XObjSpider : public XObj {
public:
	typedef void (XObjSpider::*Func)(u32 frames);

	enum Flag {
		CAN_HIT_PLAYER      = 0x800,
		DRAW_DESCENT_LINE   = 0x80,
		UPDATE_MODEL_MOUNTS = 0x20000000,
	};

	// _00-_980 = XObj
	f32 mHeading;            // _980
	f32 mSpeed;              // _984
	f32 mTargetHeading;      // _988
	f32 _98C;                // _98C, heading saved when the encounter begins
	f32 mTurnSpeed;          // _990
	f32 mTurnReturnHeading;  // _994, heading restored after turn animations
	f32 mDescentLineOpacity; // _998
	f32 mRadius;             // _99C, shadow size, also kept off the area edges
	f32 mHeightStep;         // _9A0
	s32 mState;              // _9A4
	s32 mPhase;              // _9A8
	s32 mCounter;            // _9AC
	CStatus mFlags;          // _9B0
	s32 mPrevState;          // _9B8
#if defined(VERSION_PAL)
	f32 mAnimStartFrame; // _9BC in PAL
#endif
	s32 mDefeatTicks;                 // _9BC
	f32 _9C0;                         // _9C0
	f32 _9C4;                         // _9C4
	Vec mHitPos;                      // _9C8, where it was hit from
	Vec mHome;                        // _9D4
	f32 mHitStrength;                 // _9E0
	s32 mCarryMode;                   // _9E4, selects the wall plane and carried object orientation
	s32 mHits;                        // _9E8, hits left
	s32 mInitialHits;                 // _9EC
	Vec mWallAnchor;                  // _9F0, fixed coordinate while moving along a wall
	Vec mTravelTarget;                // _9FC, destination for movement states
	Vec mAttackOrigin;                // _A08, joint position during the reach attack
	Vec mContactPoint;                // _A14, attack position used for player contact
	u8 _A20[0xA2C - 0xA20];           // _A20
	Vec mAttackTarget;                // _A2C
	f32 mAttackReach;                 // _A38
	u8 _A3C[0xA40 - 0xA3C];           // _A3C
	f32 mAttackProgress;              // _A40, fraction of the full reach
	s32 mAttackActive;                // _A44
	s32 _A48;                         // _A48, set to 10 when the reach attack starts
	Vec mAreaPos;                     // _A4C, corner of the area it stays in
	f32 mAreaWidth;                   // _A58
	f32 mAreaDepth;                   // _A5C
	Vec mStartPos;                    // _A60
	f32 _A6C;                         // _A6C
	s32 mCommand;                     // _A70, from the event scripts, 0 once handled
	s32 mArgs[5];                     // _A74
	u32 _A88;                         // _A88
	CarryInfo mCarry;                 // _A8C
	CarryInfo mSlotCarry;             // _AC8, mObject is the model claimed by mSlot
	u8 mSlot;                         // _B04, 255 for none
	u8 _B05[0xB10 - 0xB05];           // _B05
	u16 _B10;                         // _B10
	u32 _B14;                         // _B14
	u32 _B18;                         // _B18
	u32 _B1C;                         // _B1C
	u32 _B20;                         // _B20
	u32 _B24;                         // _B24
	u32 _B28;                         // _B28
	u32 _B2C;                         // _B2C
	u8 _B30[0xB50 - 0xB30];           // _B30
	u16 _B50;                         // _B50
	u32 _B54;                         // _B54
	s16 mEffectId;                    // _B58
	u16 _B5A;                         // _B5A
	XObj* mEffect;                    // _B5C
	s32 mEffectOn;                    // _B60
	Mtx mEffectAnchor;                // _B64
	s32 mDamageFlash;                 // _B94
	s32 mDamageFlashTicks;            // _B98, counts updates
	s32 mBlockingSpiderIndex;         // _B9C, -1 until a nearby Spydor is selected
	s32 mRumbleState;                 // _BA0
	s32 mRumbleTicks;                 // _BA4
	AnimSfx mSfx;                     // _BA8
	SpiderModelMount mModelMounts[8]; // _BB8
#if defined(VERSION_PAL)
	u8 _D7C[4]; // _D7C in PAL
#endif

	void SetState(s32 state)
	{
		mPhase     = 0;
		mCounter   = 0;
		mPrevState = mState;
		mState     = state;
	}

	void ClaimFreeModelSlot()
	{
		for (s32 i = 0; i < ARRAY_SIZE(lbl_8037E600); ++i) {
			if (lbl_8037E600[i] == -1) {
				mSlotCarry.mObject = lbl_8037E5C0[i];
				mSlot              = i;
				lbl_8037E600[i]    = _258;
				break;
			}
		}
	}

	XObjSpider();
#if defined(VERSION_PAL)
	virtual ~XObjSpider();
	virtual void SetAnim(s32 id, BOOL force, void* jointAnim, void* matAnim, void* shapeAnim, f32 frame, f32 rate, f32 blend,
	                     f32 blendRate);
#endif
	virtual void UpdateAnimSound(); // _148
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(XObjSpider) == 0xD68);
#elif defined(VERSION_PAL)
STATIC_ASSERT(sizeof(XObjSpider) == 0xD80);
#else
STATIC_ASSERT(sizeof(XObjSpider) == 0xD78);
#endif

extern "C" {
// draws a CarryInfo with the claimed slot's model
void fn_800EAB58(CarryInfo* carry, u8 slot, bool sideways);
void fn_800EAF18(CarryInfo* carry, u8 slot, u32 frames, s32 unused);
}

#endif
