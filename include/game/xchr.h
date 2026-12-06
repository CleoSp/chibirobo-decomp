#ifndef _GAME_XCHR_H
#define _GAME_XCHR_H

#include "game/xobj.h"
#include "game/ctpl.h"
#include "game/cptcl.h"
#include "game/xact.h"
#include "game/octamenu.h"
#include "game/xobjattachment.h"
#include "game/xobjchr.h"
#include "game/inventory.h"

// chibi robo's own object, XObjChr. the layout comes from the ctor at 0x80134694. offsets
// are usa, japan is 0x10 lower up to mPlug, see the notes after that

// chibi robo's numbers, watts, happy points and the items he holds
class Params {
public:
	s32 mExperience;      // _00
	s32 mLevel;           // _04
	s32 mRank;            // _08
	f32 mBattery;         // _0C
	f32 mMaxBattery;      // _10
	s32 mMoney;           // _14
	s32 mScrap;           // _18
	u32 _1C[8];           // _1C
	Inventory mInventory; // _3C
	// _440 vtable

	virtual ~Params(); // _08 (weak)
};
STATIC_ASSERT(sizeof(Params) == 0x444);

class CGame;

extern "C" {
s32 GetPlayerLevel(Params* params);
Params* GetPlayerParamsByIndex(CGame* game, s32 index);
}

extern "C" {
s32 fn_800DCE70(Params* stats, s16 id);
void AddPlayerScrap(Params* stats, s32 delta);
void AdjustPlayerMoney(Params* stats, s32 delta);
void AddPlayerRank(Params* stats, s32 delta);
void AdjustPlayerLevel(Params* stats, s32 delta);
void AdjustPlayerExperience(Params* stats, s32 delta);
void fn_800DD234(Params* stats);
}

// where chibi robo looks, beside the three CJointRots that turn his head
struct XObjChrLook {
	BOOL mActive;      // _00
	s32 mMode;         // _04
	u8 _08[4];         // _08
	Vec mMarkerOffset; // _0C, offset from the player to the marker above the head
	Vec mTarget;       // _18
	f32 mFade;         // _24, the marker fades in over 0.3 seconds
	f32 mPhase;        // _28, degrees
	f32 mPulse;        // _2C, 0 to 2
	u32 _30;           // _30
};
STATIC_ASSERT(sizeof(XObjChrLook) == 0x34);

// a joint that loops its own idle anim
struct XObjChrIdleJoint {
	HSD_JObj* mJObj;           // _00
	HSD_AnimJoint* mAnimJoint; // _04
	u8* _08;                   // _08, the fobj's ad_head last frame
};
STATIC_ASSERT(sizeof(XObjChrIdleJoint) == 0xC);

enum AttachmentKind {
	ATTACHMENT_NONE       = 0,
	ATTACHMENT_COPTER     = 1,
	ATTACHMENT_POPPER     = 2,
	ATTACHMENT_RADAR      = 3,
	ATTACHMENT_TOOTHBRUSH = 4,
	ATTACHMENT_SPOON      = 5,
	ATTACHMENT_MUG        = 6,
	ATTACHMENT_SQUIRTER   = 7,
	ATTACHMENT_CLEAR_SLOT = 8,
};

// Attachment levels and availability use this record format in the save file.
struct AttachmentValue {
	s32 mId;    // _00
	s32 mValue; // _04
};

struct AttachmentValues {
	AttachmentValue mEntries[9]; // _00
};
STATIC_ASSERT(sizeof(AttachmentValues) == 0x48);

// the two ring menus side by side
struct XObjChrMenu {
	AtcMenu mAtc;       // _00
	DrsMenu mDrs;       // _298, _280 in Japan
	f32 mHelpFade;      // _530, _500 in Japan
	f32 mMarkerY;       // _534
	f32 mMarkerTargetY; // _538
	f32 mMarkerX;       // _53C
	f32 mMarkerTargetX; // _540
	s32 mSel;           // _544, XObjChr _13388
	s32 mPrevSel;       // _548, put back into mSel when the rings close

	// todo: cleanup
	u8 IsOpen() const { return mAtc.mOpen != 0 || mDrs.mOpen != 0; }
};

#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(XObjChrMenu) == 0x51C);
extern "C" void SetRingMenuOption(XObjChrMenu* menu, s32 type);
#else
STATIC_ASSERT(sizeof(XObjChrMenu) == 0x54C);
#endif

enum SuitChangeStep {
	SUIT_CHANGE_IDLE        = 0,
	SUIT_CHANGE_FLASH       = 1,
	SUIT_CHANGE_WAIT_FLASH  = 2,
	SUIT_CHANGE_REMOVE      = 3,
	SUIT_CHANGE_LOAD        = 4,
	SUIT_CHANGE_APPEAR      = 5,
	SUIT_CHANGE_WAIT_APPEAR = 6,
};

class XObjChr : public XObj {
public:
	// _00-_980 = XObj
	CStatus _980;                       // _980
	CObjVec _988;                       // _988, cleared whenever he stops
	f32 mLocomotionSpeed;               // _9B8
	f32 mStickMagnitude;                // _9BC
	f32 mPreviousStickMagnitude;        // _9C0
	f32 mStickAngle;                    // _9C4, camera-relative stick heading
	f32 mPreviousStickAngle;            // _9C8
	s32 _9CC;                           // _9CC, contact object index, -1 for none
	s32 mFlaggedContact;                // _9D0, highest contact with an interaction status bit
	s32 mSupportIndices[2];             // _9D4, current and previous floor support indices
	s32 mScriptContact;                 // _9DC, contact with an object script
	XObj* mSupportObject;               // _9E0, support object or the room map
	s32 mProbeContact;                  // _9E4, object found by the expanding ground probe
	CVec mProbeObjectPosition;          // _9E8
	s32 mProbeFloor;                    // _9F8
	CVec mProbeApproach;                // _9FC
	f32 mContactDistance;               // _A0C, reach for the expanding ground probe
	s32 mCarryContactPlacement;         // _A10, placement index of a carry interaction
	BOOL mContactPromptDisabled;        // _A14
	u32 _A18;                           // _A18
	s32 mPlugPressFrames;               // _A1C
	BOOL mPlugPressStarted;             // _A20
	s32 mPoweredAttachmentClimbMode;    // _A24, ladder and rope behavior with attachments 1 to 3
	s32 mHandToolClimbMode;             // _A28, ladder and rope behavior with attachments 4, 5, 7 or 8
	s32 _A2C;                           // _A2C, 3 after his anim goes back to standing
	u32 _A30;                           // _A30
	s32 _A34;                           // _A34, flash timer
	s32 _A38;                           // _A38
	f32 _A3C;                           // _A3C
	f32 _A40;                           // _A40
	XActLift mLift;                     // _A44
	XActHang mHang;                     // _AC0
	XActJump mJump;                     // _B10
	XActLadder mLadder;                 // _B64
	XActRope mRope;                     // _BA8
	XActPush mPush;                     // _BE8
	XActTumble mTumble;                 // _C40
	XActCopter mCopter;                 // _C88
	XActPopper mPopper;                 // _CC0
	XActRadar mRadar;                   // _9438
	f32 _94F8;                          // _94F8, anim frame
	f32 _94FC;                          // _94FC, last anim frame
	XObjChrIdleJoint mIdleJoint[4];     // _9500
	s32 _9530;                          // _9530, idle joint cooldown
	HSD_JObj* mAttachmentIdleJoint;     // _9534
	HSD_AnimJoint* mAttachmentIdleAnim; // _9538
	CJointRot mJointRot[3];             // _953C
	XObjChrLook mLook;                  // _959C
	s32 mAttachment;                    // _95D0, the AtcMenu pick
	s32 mAttachmentRequest;             // _95D4, -1 when there's none
	s32 mAttachmentStep;                // _95D8
	BOOL mAttachmentScriptUse;          // _95DC, the script supplies the tool-use action
	s32 mDeferredContactAction;         // _95E0, resume the interaction after changing equipment
	s32 mPendingContactAction;          // _95E4, ladder (1) or rope (2) awaiting the equipment change
	Vec mFloorTriangle[3];              // _95E8, world coordinates of the map floor triangle
	CObjVec _960C;                      // _960C
	CVec _963C;                         // _963C
	Params mParams;                     // _964C
	f32 mFallDistance;                  // _9A90, accumulated vertical drop since leaving a support
	f32 mJointClampAngles[3];           // _9A94, previous angles subject to the pose clamp
	f32 mJointClamp;                    // _9AA0
	f32 mJointClampTarget;              // _9AA4
	f32 _9AA8;                          // _9AA8, the cameras put _9AAC back here
	f32 _9AAC;                          // _9AAC
	f32 mCameraStickAngle;              // _9AB0, stick heading at the camera adjustment
	u8 _9AB4[0x9AC0 - 0x9AB4];          // _9AB4
	XObj* mPendingContact;              // _9AC0, object for the pending stick-driven action
	f32 mContactProgress;               // _9AC4
	u8 _9AC8[0x9AD0 - 0x9AC8];          // _9AC8
	XObjPlug mPlug;                     // _9AD0
	XObjCopter mCopterObj;              // _B1B0, _B180 in japan
	XObjPopper mPopperObj;              // _BB38, _BAF8 in japan
	XObjRadar mRadarObj;                // _C4C0, _C470 in japan
	XObjOX mOXObj;                      // _CE58, _CDF8 in japan
	s32 mSuitLoad;                      // _D7E0, _D770 in japan
	s32 mSuitChangeStep;                // _D7E4
	s32 mSuit;                          // _D7E8, the DrsMenu pick
	s32 mSuitRequest;                   // _D7EC
	s32 mSuitSpecial;                   // _D7F0
	u32 _D7F4;                          // _D7F4
	XObj mSuitObj[9];                   // _D7F8, _D788 in japan
	HSD_JObj* mSuitJoint[9];            // _12D78
	s32 mFloorType;                     // _12D9C
	// todo: should be an XPad but japan's ctor schedules worse with it, callers cast for now
	u8 mPad[0x54];                 // _12DA0, _12CA0 in japan
	BOOL mPadReset;                // _12DF4, XPad's mReset
	f32 _12DF8;                    // _12DF8, heading he walks towards
	AttachmentValues mAttachments; // _12DFC, goes in the save as is
	XObjChrMenu mMenu;             // _12E44, _12D44 in japan
	OXMenu mOXMenu;                // _13390, _13260 in japan
	BOOL _146D8;                   // _146D8, scripts enable the floor-clearance test
	CPtcl mPtcl;                   // _146DC, _1329C in japan
	CPtclDust3 mPtcls[50];         // _146F0
	CTexObj mTex[2];               // _15690
	u32 _15890;                    // _15890
	s16 mSavedTarget;              // _15894, _14454 in japan, the lifted object's id while he's reset
	u16 _15896;                    // _15896
	s32 mSavedTargetAnim;          // _15898
	s32 mSavedTargetState;         // _1589C
	XObj* mPendingTarget;          // _158A0
	BOOL _158A4;                   // _158A4
	s32 _158A8;                    // _158A8, saved
	union {
		GXColor mItemTint; // _158AC, _1446C in japan, tints the held item and its particles
		s32 mItemTintWord; // _158AC, the save copies it as a word
	};
	f32 mHeadOffset;        // _158B0, _14470 in japan
	BOOL mHeadOffsetReady;  // _158B4
	s32 _158B8;             // _158B8, idle mode, 1 looks at the camera, 2 fidgets
	s32 _158BC;             // _158BC, idle timer
	u32 _158C0;             // _158C0
	CVec _158C4;            // _158C4
	CJAnim mAttachmentAnim; // _158D4, _14494 in japan, the attachment's anims
	CJAnim mSuitAnim;       // _15958, _14510 in japan, the suit's anims

	// out of line as fn_8014102C
	void ResetCameraValue()
	{
		if (mHang.mState != 5 && mRope.mState != 5 && mLadder.mState != 5 && mPush.mState != 2) {
			_9AA8 = _9AAC;
		}
	}

	// todo: cleanup
	s32 GetAttachment() const { return mAttachmentRequest >= 0 ? mAttachmentRequest : mAttachment; }

	XObjChr();
};

// A suit joint whose animation is read from the same path in the suit's archive.
struct XObjChrItemAnim {
	s32 mItem;
	s32 mDepth;
	s32 mPath[16];
	f32 mStartFrame;
};
STATIC_ASSERT(sizeof(XObjChrItemAnim) == 0x4C);

extern "C" {
extern XObjChrItemAnim lbl_80226130[];
// Runs the player actions with one snapshot of the current animation.
void fn_800AB6E0(XObjChr* player, u32 frames);
// Finds the support object for the expanding contact probe. Returns -1 on a miss.
s32 fn_800ABDF8(XObjChr* player, f32 extraReach);
// Applies one update of player motion, support collision, and contact-driven actions.
void fn_800AC660(XObjChr* player, u32 frames, f32 strength, f32 angle);
// Dispatches button actions and returns the resulting movement weight.
f32 fn_800B35CC(XObjChr* player, u32 frames);
// Updates the player from controller input through movement, animation and effects.
void fn_800B5E34(XObjChr* player, u32 frames);
// Installs a loaded costume and rebinds the player's model joints.
void fn_800B7D54(XObjChr* player);
// Restores the base model and releases the active costume's resources.
void fn_800B8850(XObjChr* player);
// Advances the costume change, including the visual transition and asset loads.
void fn_800B9134(XObjChr* player);
// Gets the first-person eye position from the player model's joints.
Vec fn_800A09BC(XObjChr* player);
// Stops player movement when entering first-person view.
void fn_800BADAC(XObjChr* player);
}

#endif
