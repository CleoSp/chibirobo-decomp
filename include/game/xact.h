#ifndef _GAME_XACT_H
#define _GAME_XACT_H

#include "game/xobj.h"
#include "game/cptcl.h"
#include "game/cscrn.h"
#include "game/xaction.h"

// chibi robo's actions, XAction and its XAct* kinds from RTTI. every one of them sits in
// XObjChr and shares XAction's two virtuals. offsets are the same in every region

class CPadOne;
class XObjChr;
struct HSD_Generator;

class XAction {
public:
	XObjChr* mOwner; // _00
	s32 mState;      // _04, 0 while idle
	// _08 vtable

	virtual void Init(XObjChr* owner); // _08, 0x800BBD7C
	virtual void Reset();              // _0C, 0x800BB708

	s32 mMoveDirection; // _0C
	CVec _10;           // _10, offset from the grip point on the rope or the target being pushed
	XObj* mTarget;      // _20
	s32 _24;            // _24, XActPush::GripTracking during push
	s32 mTargetFloor;   // _28, the target's _784 when it was picked

	// todo: cleanup
	void SetTarget(XObj* target)
	{
		mTarget      = target;
		mTargetFloor = mTarget->_784;
	}
	void SetState(s32 state, XObj* target)
	{
		mState = state;
		if (target != NULL) {
			SetTarget(target);
		}
	}
};
STATIC_ASSERT(sizeof(XAction) == 0x2C);

extern "C" void fn_800C5A7C(XAction* action, f32 angle);
extern "C" BOOL IsPlayerActionMoveDirection(const XAction* action, s32 wanted);
extern "C" Vec GetTargetFloorPosition(const XAction* action);

// Object pose states driven by the lift animation controller.
enum CarryMode {
	CARRY_IDLE                    = 0,
	CARRY_START_PICKUP            = 1,
	CARRY_BLEND_PICKUP            = 2,
	CARRY_FINISH_PICKUP           = 3,
	CARRY_FOLLOW                  = 4,
	CARRY_PUT_DOWN                = 5,
	CARRY_CONNECT_PLUG            = 6,
	CARRY_DISCONNECT_PLUG         = 7,
	CARRY_CONNECT_PLUG_ALT        = 8,
	CARRY_PLUG_WAIT               = 9,
	CARRY_DISCONNECT_PLUG_ALT     = 10,
	CARRY_CONNECT_PLUG_0400       = 11,
	CARRY_FOLLOW_CONNECTED_PLUG   = 12,
	CARRY_DISCONNECT_PLUG_0400    = 13,
	CARRY_FINISH_PICKUP_ALT       = 14,
	CARRY_COLLECT_ITEM            = 15,
	CARRY_USE_HAND_MATRIX         = 16,
	CARRY_RELEASE_ITEM            = 17,
	CARRY_USE_HAND_MATRIX_ALT     = 18,
	CARRY_CLEAR_HAND_MATRIX       = 19,
	CARRY_RELEASE_AFTER_ANIMATION = 20,
};

// picking things up and carrying them
class XActLift : public XAction {
public:
	f32 _2C;                     // _2C, frame countdown during pickup and charging
	CVec mCarryOffset;           // _30, from the carry joint to the target at pickup
	f32 mCarryYawOffset;         // _40, initial difference from the player's yaw
	u32 _44;                     // _44
	s16 _48;                     // _48, requested attachment item ID, -1 when absent
	u8 _4A[2];                   // _4A
	XObj* mPendingItem;          // _4C, attachment being loaded
	XObj* mPlugEventObject;      // _50, script object associated with the plug action
	u32 _54;                     // _54, copied to XObjPlug's _D3C
	f32 mPlugChargeStep;         // _58, power passed to the object this frame
	s32 mBrushEffectId;          // _5C
	HSD_Generator* mBrushEffect; // _60
	BOOL mBrushContactPending;   // _64
	s32 mMugEffectId;            // _68
	HSD_Generator* mMugEffect;   // _6C
	s32 mSprayEffectId;          // _70
	HSD_Generator* mSprayEffect; // _74
	BOOL mSprayContactPending;   // _78
};
STATIC_ASSERT(sizeof(XActLift) == 0x7C);

class XActHang : public XAction {
public:
	enum State {
		IDLE            = 0,
		APPROACH_LEDGE  = 1,
		TURN_TO_HANG    = 2,
		GRAB_FROM_JUMP  = 3,
		GRAB_TRANSITION = 4,
		HANGING         = 5,
		CLIMB           = 6,
		CLIMB_ALT       = 7,
		FORCE_DROP      = 8,
		DROP            = 9,
		FALLING         = 10,
		LANDING         = 11,
	};

	BOOL mStickPointsAway; // _2C
	Vec mTargetOffset;     // _30, player position relative to the target during the grab transition
	Vec mFloorAnchor;      // _3C, planar pivot for moving around a round floor
	f32 mFloorDistance;    // _48, planar distance to the pivot
	u8 _4C[0x50 - 0x4C];   // _4C
};
STATIC_ASSERT(sizeof(XActHang) == 0x50);

extern "C" void fn_800CDBA8(XActHang* action);

class XActJump : public XAction {
public:
	enum State {
		IDLE             = 0,
		START_FALL       = 1,
		FALLING          = 2,
		FALL_FROM_LEDGE  = 3,
		MEDIUM_LANDING   = 4,
		HARD_LANDING     = 5,
		STUNNED          = 6,
		RECOVERING       = 7,
		LOW_STEP_START   = 8,
		LOW_STEP_RISE    = 9,
		LOW_STEP_FINISH  = 10,
		MID_STEP_START   = 11,
		MID_STEP_RISE    = 12,
		MID_STEP_FINISH  = 13,
		HIGH_STEP_START  = 14,
		HIGH_STEP_RISE   = 15,
		HIGH_STEP_FINISH = 16,
		FALL_FROM_STEP   = 17,
		LIGHT_LANDING    = 18,
		SHORT_LANDING    = 19,
	};

	Vec mStepPosition;   // _2C, running X/Z position and starting Y
	f32 mStepHeight;     // _38, vertical travel of the step
	f32 mStepPhase;      // _3C, rise angle from 0 to pi/2
	f32 mStepRate;       // _40, rise angle per frame
	f32 mStepForward;    // _44, forward travel factor, zero when blocked
	f32 mStrength;       // _48
	f32 mTargetStrength; // _4C
	f32 mStepTargetY;    // _50, surface height recorded before the rise
};
STATIC_ASSERT(sizeof(XActJump) == 0x54);

extern "C" void fn_800CA0B4(XActJump* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);

class XActLadder : public XAction {
public:
	enum State {
		IDLE              = 0,
		MOUNT_FROM_BOTTOM = 1,
		MOUNT_FROM_TOP    = 2,
		MOUNT_FROM_LEDGE  = 3,
		ENTER_CLIMB       = 4,
		CLIMBING          = 5,
		LEAVE_AT_TOP      = 6,
		LEAVE_AT_BOTTOM   = 7,
		FORCED_DROP       = 8,
		LET_GO            = 9,
		FALLING           = 10,
		LANDING           = 11,
	};

	BOOL mDropRequested;   // _2C, B was pressed during the climb
	Vec mApproachAnchor;   // _30, horizontal destination, follows the ladder
	f32 mApproachDistance; // _3C, distance remaining to the destination
	f32 mApproachYaw;      // _40, heading from the destination toward Chibi
};
STATIC_ASSERT(sizeof(XActLadder) == 0x44);

extern "C" void fn_800C7BC4(XActLadder* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);

class XActRope : public XAction {
public:
	enum State {
		IDLE              = 0,
		MOUNT_FROM_BOTTOM = 1,
		MOUNT_FROM_TOP    = 2,
		MOUNT_FROM_LEDGE  = 3,
		ENTER_CLIMB       = 4,
		CLIMBING          = 5,
		LEAVE_AT_TOP      = 6,
		FORCED_DROP       = 7,
		LET_GO            = 8,
		FALLING           = 9,
		LANDING           = 10,
		HARD_LANDING      = 11,
	};

	enum MoveDirection {
		SLIDE_DOWN        = -1,
		HOLD              = 0,
		CLIMB_UP          = 1,
		FINISH_CLIMB_STEP = 2,
	};

	Vec mApproachAnchor;   // _2C, horizontal mount position in world space
	f32 mApproachDistance; // _38
	f32 mApproachYaw;      // _3C
};
STATIC_ASSERT(sizeof(XActRope) == 0x40);

extern "C" void fn_800C5B98(XActRope* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);

class XActPush : public XAction {
public:
	enum State {
		IDLE      = 0,
		GRABBING  = 1,
		HOLDING   = 2,
		RELEASING = 3,
	};

	enum GripTracking {
		STOP_TRACKING = 0,
		CAPTURE_GRIP  = 1,
		FOLLOW_GRIP   = 2,
	};

	enum MoveDirection {
		PULL = -1,
		PUSH = 1,
	};

	static const u64 TARGET_HELD = 0x0800000000000000ULL;

	u8 _2C[0x34 - 0x2C]; // _2C
	CVec _34;            // _34
	CVec _44;            // _44
	BOOL mTargetClamped; // _54, movement reached the target object's position limit
};
STATIC_ASSERT(sizeof(XActPush) == 0x58);

extern "C" {
void fn_800C494C(XActPush* action, u32 frames);
void fn_800C5270(XActPush* action, s32 anim, HSD_AObj* animation, u32 frames, f32 frame, f32 endFrame);
}

// the ring on the floor around him while he tumbles
struct XActTumbleFade {
	BOOL mActive; // _00
	Vec mOffset;  // _04, from his feet, turned with him
	f32 mAmount;  // _10
};
STATIC_ASSERT(sizeof(XActTumbleFade) == 0x14);

class XActTumble : public XAction {
public:
	XActTumbleFade mFade; // _2C
	u8 _40[0x44 - 0x40];  // _40
	s32 _44;              // _44
};
STATIC_ASSERT(sizeof(XActTumble) == 0x48);

class XActCopter : public XAction {
public:
	enum State {
		IDLE                = 0,
		OPEN                = 1,
		CLOSE               = 2,
		GLIDE               = 3,
		DESCEND             = 4,
		DESCEND_WITH_MOTION = 5,
		LAND                = 6,
		DESCEND_ANIM_38     = 7,
		DESCEND_ANIM_1A     = 8,
		LAND_ALT            = 9,
	};

	f32 mFlightFrames; // _2C, remaining glide time
	f32 mBobPhase;     // _30, radians
	f32 mBobHeight;    // _34, vertical offset applied to Chibi's model
};
STATIC_ASSERT(sizeof(XActCopter) == 0x38);

extern "C" {
void fn_800C2DB0(XActCopter* act, u32 frames, f32 bobRate);
void fn_800C2EB8(XActCopter* act, s32 animId, const HSD_AObj* animation, u32 frames, f32, f32);
void fn_800C361C(XActCopter* act, const CPadOne* pad, f32* weight);
}

// one of the popper's rings, drawn as two glow sprites and a soft disc
struct XActPopperRing {
	Vec mPos;    // _00
	f32 mAmount; // _0C, 0 when it's gone
	f32 mRadius; // _10
	u32 mColor;  // _14
};
STATIC_ASSERT(sizeof(XActPopperRing) == 0x18);

// one popper shot, it keeps its last ten positions for the trail
struct XActPopperShot {
	BOOL mActive;              // _00
	CVec mPos;                 // _04
	f32 mYaw;                  // _14
	f32 mPitch;                // _18
	f32 mSpeed;                // _1C, distance per step
	f32 mDistanceTraveled;     // _20
	f32 mRange;                // _24
	f32 _28;                   // _28, 3.0 for a full charge and 1.0 otherwise
	f32 mStrength;             // _2C
	s32 mKind;                 // _30, 1 for the small shot
	XObj* mHomingTarget;       // _34
	XObj* mHitTarget;          // _38, notified after the shot goes inactive
	Vec mHistory[10];          // _3C
	XActPopperRing mRing[2];   // _B4
	CPtcl mPtcl;               // _E4
	CPtclDust2 mPtcls[40];     // _F8
	HSD_Generator* mGen;       // _D78
	HSD_Generator* mChargeGen; // _D7C
	HSD_JObj* mJoint;          // _D80

	XActPopperShot();
};
STATIC_ASSERT(sizeof(XActPopperShot) == 0xD84);

// the popper's charge effect
struct XActPopperCharge {
	BOOL mActive;              // _00
	f32 mAmount;               // _04, 0 to 1
	Vec mPos;                  // _08, world position of the charge effect
	HSD_Generator* mGen;       // _14
	HSD_Generator* mChargeGen; // _18
	HSD_JObj* mJoint;          // _1C

	void Reset();
};
STATIC_ASSERT(sizeof(XActPopperCharge) == 0x20);

// the chibi-blaster
class XActPopper : public XAction {
public:
	enum State {
		IDLE            = 0,
		DRAW            = 1,
		DRAW_FINISH     = 2,
		RETURN_TO_READY = 3,
		CHARGING        = 4,
		REPEAT_SHOT     = 5,
		CHARGED_SHOT    = 6,
		QUICK_SHOT      = 7,
		WAIT_FOR_SHOT   = 8,
		PUT_AWAY        = 9,
		PUT_AWAY_FINISH = 10,
	};

	f32 mShotStrength;        // _2C, also the battery spent by this shot
	XActPopperShot mShot[10]; // _30
	XActPopperCharge mCharge; // _8758
};
STATIC_ASSERT(sizeof(XActPopper) == 0x8778);

extern "C" {
void fn_800C2D18(XActPopperShot* shot);
CVec fn_800C159C(const CVec& position, f32 amount);
void fn_800C186C(XActPopperShot* shot, u32 frames);
void fn_800C2A14(XActPopperShot* shot, const Vec* pos, s32 kind, XObj* target, f32 yaw, f32 pitch, f32 chargeVariant, f32 speed, f32 range,
                 f32 strength);
}

class XActRadar : public XAction {
public:
	enum State {
		IDLE       = 0,
		OPEN       = 1,
		CLOSE      = 2,
		START_SCAN = 3,
		SWEEP      = 4,
		FINISH_AIM = 5,
	};

	struct AimAxis {
		f32 mAngle;
		f32 mTarget;
		f32 mReached; // set to 1.0 once the angle crosses or reaches its target
	};

	XObj* mScanTarget;    // _2C
	AimAxis mYaw;         // _30, relative to the player
	AimAxis mPitch;       // _3C, relative to the dish
	CScrnColor mColor[2]; // _48
	f32 mFade;            // _B0
	f32 mAngle[2];        // _B4, marker spin
	f32 mDistance;        // _BC, between object bounds, NAN without a target
};
STATIC_ASSERT(sizeof(XActRadar) == 0xC0);

extern "C" XObj* fn_800BE738(XActRadar* action);

#endif
