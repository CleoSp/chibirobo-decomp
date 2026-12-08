#ifndef _GAME_WII_XOBJCHR_H
#define _GAME_WII_XOBJCHR_H

#include "game/wii/xobj.h"
#include "game/wii/cgame.h"
#include "game/wii/xact.h"
#include "game/wii/xobjattachment.h"
#include "game/wii/octamenu.h"

// the suit change's spiral, the GameCube's types of game/xobjchrstate.h
struct SuitParticle {
	Vec position;
	f32 scale;
	u32 color;
	f32 angle;
};

struct SuitChangeEffect {
	BOOL active;
	SuitParticle rings[2][10];

	void Reset()
	{
		active = FALSE;
		for (u32 ring = 0; ring < ARRAY_SIZE(rings); ++ring) {
			for (u32 particle = 0; particle < ARRAY_SIZE(rings[ring]); ++particle) {
				rings[ring][particle].scale = 0.0f;
				rings[ring][particle].angle = 0.0f;
			}
		}
	}
};

struct PointPtcl;

// the Chibi-Robo character object, the GameCube's XObjChr (game/xchr.h) grown on the Wii XObj. The member
// types are the ones retail's ctor (0x800BECE8) and dtor (0x800C14A0) build and unwind, the names the
// GameCube's where the member is the same
class XObjChr : public XObjChrBase {
public:
	// the dust pool the character's own effects draw from: retail RTTI names it
	// XObjChr::CPtclSet, a DustParticlePool that adds a virtual at _08
	class CPtclSet : public DustParticlePool {
	public:
		CPtclSet();
		~CPtclSet();
		virtual void vf08(CGs* gs); // _08, fn_800C6418: mPtcl's render state, set before each draw
	};

	XObjChr();
	virtual ~XObjChr();

	virtual void Release();                             // _40, the GameCube's plus the suit teardown RemovePlayerSuit did
	virtual void SetMoveDir(const Vec* dir, f32 speed); // _100
	using XObj::SetAnim;
	virtual void SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate); // _108
	virtual void UpdateAnim(f32 speed);                                                      // _118
	virtual void InitializeObject();                                                         // _14C
	virtual void ResetForNewGame();                                                          // _150
	virtual void ResetObjectState();                                                         // _154, the player state back to its defaults
	virtual BOOL LoadFromPlacement(const CoordInfo& info);                                   // _158, the stage load, one step a frame
	virtual void UpdateObject(u32 frames);                                                   // _164
	virtual void DrawWithView(Mtx view);                               // _178, himself or the current suit, then the attachments
	virtual void DrawReflection(Mtx view);                             // _17C
	virtual void DrawGroundShadow(f32 opacity);                        // _180, nothing up close to the camera
	virtual void DrawGroundShadowAt(const Vec* origin, f32 opacity);   // _184, the mug's blob or the joint's
	virtual void DrawObjectEffects();                                  // _188
	virtual void DrawCollisionShapes();                                // _18C
	virtual void DrawScreenOverlay();                                  // _190
	virtual void DrawDebugStatus();                                    // _194
	virtual void ApplyMaterialPresets(const u32* flags);               // _1A0, forwards the flags to everything he wears
	virtual void SetDestinationAlpha(BOOL enabled, u8 value);          // _1A4, the fade on himself and his attachments
	virtual void vf1A8(f32);                                           // _1A8, empty on the player
	virtual Vec GetCameraTarget();                                     // _1B0, the animated look target and its position history
	virtual void SetBaseMtx(Mtx mtx);                                  // _1B4, his own plus the nine suits'
	virtual void ClearBaseMtx();                                       // _1B8, same
	virtual void vf1BC(s32 mode);                                      // _1BC, culls him and the visible attachments
	virtual void SetCullMode(s32 mode);                                // _1C0
	virtual void ResetCullMode();                                      // _1C4
	virtual void SetColor(s32 blend, u8 r, u8 g, u8 b, f32 time);      // _1F0
	virtual s32 HandleEventCommand(s32 count, s32* args);              // _1E8
	virtual void OnHitFromPosition(const Vec& position, f32 strength); // _1FC
	virtual void PauseSounds(f32 fade);                                // _20C
	virtual void ResumeSounds(f32 fade);                               // _210
	// StartEye passes 1, EndEye 0
	virtual void vf28C(BOOL hide); // _28C, hides his head nodes and the worn suit's
	// the popper action passes 1 while the popper is out
	virtual void vf290(BOOL hide); // _290, hides his left-arm nodes and the worn suit's

	// snaps his heading back unless a hang, rope, ladder or push action holds it
	void ResetCameraValue()
	{
		if (mHang.mState != 5 && mRope.mState != 5 && mLadder.mState != 5 && mPush.mState != 2) {
			mHeldMoveAngle = mMoveAngle;
		}
	}
	// the attachment chibi robo works with: the pending pick while the ring is closing, else the
	// current one, as AtcMenu::ConfirmSelection in xobj_chr.cpp computes it
	s32 GetAttachment() const { return mAttachmentRequest >= 0 ? mAttachmentRequest : mAttachment; }

	void CaptureControl()
	{
		mPlayerStatus.mFlags = 0;
		mPlayerStatus.mFlags |= 0x80000000;
	}

	void LockControl()
	{
		mPlayerStatus.mFlags = 0;
		mPlayerStatus.mFlags |= 0x40000000;
		mPad.mReset = FALSE;
	}

	void RestoreControl()
	{
		mPlayerStatus.mFlags = 0;
		mPlayerStatus.mFlags |= 0x20000000;
		mPlayerStatus.mFlags |= 7;
		mPad.mReset = TRUE;
	}
	// the GameCube's GetHeight with the flag inverted: _1B7B8 is up while he stands on the floor, so the
	// height above it only counts while it's clear
	f32 GetHeight() const { return mOnGround ? 0.0f : mMoveTranslate.y - mFloorHit.mHeight; }
	// a copy of the aim the eye camera steers with; the popper's muzzle math takes it by value
	Vec GetEyeAim() const { return mEyeAim.mValue; }

	// _00-_9CC = XObjChrBase
	CStatus32 mPlayerStatus;          // _9CC, bit 0x20000000 lets the eye camera open
	CObjVec mMotion;                  // _9D4, how he moves this frame
	f32 mMoveSpeed;                   // _A04, the magnitude of his requested movement
	f32 mStick[4];                    // _A08
	s32 mHitObjectIndex;              // _A18, the closest object under his interaction probe
	s32 mActionObjectIndex;           // _A1C, the closest one offering an action
	s32 mFloorContactObjects[3];      // _A20, current, previous and event floor contacts, -1 for none
	XObj* mFloorSupport;              // _A2C, the object or map supporting him
	s32 mPreviousContactObject;       // _A30, the object his automatic approach last used
	CVec mContactPos;                 // _A34, the automatic approach target's position
	s32 mLastContactFloorIndex;       // _A44, the automatic approach target's floor
	CVec mEdgePos;                    // _A48, the automatic approach target's edge position
	f32 mNearDistance;                // _A58, 2.0 while nothing is near
	s32 mAutoActionFrames;            // _A5C, frames spent on the current automatic approach
	Vec mAutoActionStart;             // _A60, where that approach began
	s32 mLetickerIndex;               // _A6C, the clear leticker's object index, -1 for none
	s32 _0A70;                        // _A70, cleared on reset
	u32 mLiftPlugFlags;               // _A74, the GameCube's word; bit 0x80 is the lifted plug's
	s32 mAPressed;                    // _A78
	s32 mPressTimer;                  // _A7C, frames A has been held
	s32 mAttachmentActionType;        // _A80
	s32 mToolActionType;              // _A84
	s32 mIdleLoops;                   // _A88, idle anim loops before the next idle move
	f32 mIdleTimer;                   // _A8C, the GameCube XObjChr's: 0 while he moves, counts up standing still
	s32 mFlashTimer;                  // _A90
	s32 mFlashCount;                  // _A94, frames the flash has run
	f32 mHitStrength;                 // _A98, the last hit's strength
	f32 mMoveSpeedScale;              // _A9C
	XActLift mLift;                   // _AA0, the carry action; its mState decides whether looking is free, mTarget is what he carries
	XActHang mHang;                   // _B50
	XActJump mJump;                   // _BA0
	XActLadder mLadder;               // _BF4
	XActRope mRope;                   // _C38
	XActPush mPush;                   // _C78
	XActTumble mTumble;               // _CD0
	XActCopter mCopter;               // _D18
	XActPopper mPopper;               // _D50
	XActRadar mRadar;                 // _95D4
	FrameEventTime mFrameTime;        // _9694, where the running anim's frame events are
	s32 _969C;                        // _969C, cleared on reset; maybe the GameCube's mIdleJointCooldown
	s32 mBlinkWait;                   // _96A0, frames until he blinks again
	s32 mBlinkFrame;                  // _96A4, where the eyelids are in a blink, -1 between blinks
	s8 mBlinkAnims[0x168];            // _96A8, by anim id % 1000, set where he may blink
	XObjScnCamInitRec mEyeAimRecord;  // _9810, a camera aim record fn_800C659C fills; the eye aim
	XObjScnCamInitRec mHeadAimRecord; // _987C, the head aim; the menus snap it and ExecCallbackB applies it to head_chn
	XObjChrLook mLook;                // _98E8
	s32 mAttachment;                  // _9920, the AtcMenu pick
	s32 mAttachmentRequest;           // _9924, -1 when there's none
	s32 mAttachmentStep;              // _9928, how far the attachment change is
	s32 mScriptAttach;                // _992C, an attachment the running script asks for
	s32 mNextClimbType;               // _9930, the climb queued for the next grab
	s32 mClimbType;                   // _9934, the climb he is on
	Vec mFloorTriangle[3];            // _9938, the map triangle under him
	CObjVec mSlopeMotion;             // _995C, the downhill drift
	CVec mFloorSlope;                 // _998C
	Params mParams;                   // _999C
	f32 mFallDistance;                // _9DE0
	f32 mCameraTarget[3];             // _9DE4, NANed while the camera keeps no target point
	f32 mCameraTargetMargin;          // _9DF0
	f32 mCameraTargetMarginSetting;   // _9DF4
	f32 mHeldMoveAngle;               // _9DF8, the heading the player snaps back to after a look
	f32 mMoveAngle;                   // _9DFC
	f32 mHeldStickAngle;              // _9E00, NANed while no stick direction is held
	s32 mBatteryWarningFrames;        // _9E04
	f32 mBatteryWarningFade;          // _9E08
	f32 mBatteryWarningAngle;         // _9E0C
	XObj* mGaugeTarget;               // _9E10, the object the battery gauge sits over
	f32 mGaugeTime;                   // _9E14
	s32 mLoadStep;                    // _9E18, the step of LoadFromPlacement's stage load to resume at
	u8 _9E1C[0x9E20 - 0x9E1C];
	XObjPlug mPlug;                // _9E20
	XObjCopter mCopterObj;         // _B580
	XObjPopper mPopperObj;         // _BF30
	XObjRadar mRadarObj;           // _C8E0
	XObjOX mOXObj;                 // _D2A0
	PlayerSuits mSuits;            // _DC50, the suit objects at _18 and their extra parts at _5868
	XPad mPad;                     // _18BE8
	f32 mWalkHeading;              // _19E98, NANed until he walks
	AttachmentValues mAttachments; // _19E9C, goes in the save as is
	XObjChrMenu mMenu;             // _19EE4, the attachment and costume rings
	OXMenu mOXMenu;                // _1A420
	// nonzero while he stands on the floor: GetHeight reads 0 and the movement's floor snap skips; only bit 0's
	// writers are decoded so far, the word reads as a whole
	u32 mOnGround;         // _1B7B8
	CPtclSet mDust;        // _1B7BC, the puff pool objects burst into
	CTexObj mTex[2];       // _1C774, the two dust textures
	s32 _1C97C;            // _1C97C, cleared in ResetForNewGame
	s16 mSavedTarget;      // _1C980, the carried object's item index while a release drops it
	u8 _1C982[2];          // _1C982
	s32 mSavedTargetAnim;  // _1C984, its playing anim
	s32 mSavedTargetState; // _1C988, mLift's target state at the release
	XObj* mPendingTarget;  // _1C98C, the respawned carry object RestorePlayerHeldItem waits on
	BOOL mBatteryDrains;   // _1C990, TRUE while his battery runs down and an empty battery stops him
	s32 mSquirterContent;  // _1C994
	union {
		GXColor mItemTint; // _1C998, tints the held item
		s32 mItemTintWord; // _1C998, the save copies it as a word
	};
	f32 mHeadOffset;             // _1C99C
	BOOL mHeadOffsetReady;       // _1C9A0
	s32 mGroundType;             // _1C9A4, the floor he walks on, picks the footstep sounds
	CVec _1C9A8;                 // _1C9A8, the GameCube's _158C4; the spider boss zeroes it while flag 0x400 is up
	f32 _1C9B8[3];               // _1C9B8, read by index; the movement code tests [2] above 0
	f32 _1C9C4[2];               // _1C9C4, two more of the same block, cleared with it on reset
	CObjVec mEyeAim;             // _1C9CC, the pitch and yaw the eye camera aims shots with, eased toward mTarget
	CJArchive mAttachmentAnim;   // _1C9FC, the attachment's own animation file
	CJArchive mSuitAnim;         // _1CB44, the worn suit's animation file
	nw4r::g3d::ScnRoot* m_pRoot; // _1CC8C, retail's assert names it
	AnimSfxActor mActor[1];      // _1CC90, retail builds/destroys via __construct_array/__destroy_arr(count 1)
	u8 _1CC9C[0x1CCA0 - 0x1CC9C];
};
STATIC_ASSERT(sizeof(XObjChr) == 0x1CCA0);
STATIC_ASSERT(offsetof(XObjChr, mPlayerStatus) == 0x9CC);
STATIC_ASSERT(offsetof(XObjChr, mStick) == 0xA08);
STATIC_ASSERT(offsetof(XObjChr, mContactPos) == 0xA34);
STATIC_ASSERT(offsetof(XObjChr, mNearDistance) == 0xA58);
STATIC_ASSERT(offsetof(XObjChr, mLiftPlugFlags) == 0xA74);
STATIC_ASSERT(offsetof(XObjChr, mLift) == 0xAA0);
STATIC_ASSERT(offsetof(XObjChr, mPopper) == 0xD50);
STATIC_ASSERT(offsetof(XObjChr, mRadar) == 0x95D4);
STATIC_ASSERT(offsetof(XObjChr, mFrameTime) == 0x9694);
STATIC_ASSERT(offsetof(XObjChr, mBlinkAnims) == 0x96A8);
STATIC_ASSERT(offsetof(XObjChr, mEyeAimRecord) == 0x9810);
STATIC_ASSERT(offsetof(XObjChr, mHeadAimRecord) == 0x987C);
STATIC_ASSERT(offsetof(XObjChr, mLook) == 0x98E8);
STATIC_ASSERT(offsetof(XObjChr, mScriptAttach) == 0x992C);
STATIC_ASSERT(offsetof(XObjChr, mParams) == 0x999C);
STATIC_ASSERT(offsetof(XObjChr, mCameraTarget) == 0x9DE4);
STATIC_ASSERT(offsetof(XObjChr, mHeldStickAngle) == 0x9E00);
STATIC_ASSERT(offsetof(XObjChr, mLoadStep) == 0x9E18);
STATIC_ASSERT(offsetof(XObjChr, mPlug) == 0x9E20);
STATIC_ASSERT(offsetof(XObjChr, mOXObj) == 0xD2A0);
STATIC_ASSERT(offsetof(XObjChr, mSuits) == 0xDC50);
STATIC_ASSERT(offsetof(XObjChr, mPad) == 0x18BE8);
STATIC_ASSERT(offsetof(XObjChr, mWalkHeading) == 0x19E98);
STATIC_ASSERT(offsetof(XObjChr, mMenu) == 0x19EE4);
STATIC_ASSERT(offsetof(XObjChr, mOXMenu) == 0x1A420);
STATIC_ASSERT(offsetof(XObjChr, mOnGround) == 0x1B7B8);
STATIC_ASSERT(offsetof(XObjChr, mDust) == 0x1B7BC);
STATIC_ASSERT(offsetof(XObjChr, mTex) == 0x1C774);
STATIC_ASSERT(offsetof(XObjChr, mGroundType) == 0x1C9A4);
STATIC_ASSERT(offsetof(XObjChr, _1C9A8) == 0x1C9A8);
STATIC_ASSERT(offsetof(XObjChr, mEyeAim) == 0x1C9CC);
STATIC_ASSERT(offsetof(XObjChr, mAttachmentAnim) == 0x1C9FC);
STATIC_ASSERT(offsetof(XObjChr, m_pRoot) == 0x1CC8C);

extern "C" {
// where the carried object hangs, in the world
CVec fn_800E5A2C(XObj* player);
// the suit objects' hide flags (xobj_chr.cpp): the player's vf28C/vf290 store his own and forward to the
// worn suit (XObjDress), which stores the same flag on itself and then walks the same
// node list
void fn_800F3E9C(XObj* self, BOOL hide);
void fn_800F403C(XObj* self, BOOL hide);
void ApplyPlayerHitReaction(XObjChr* chr, BOOL start, BOOL cancel, f32 value);
s32 GetAttachmentCountById(AttachmentValues* values, s32 id);
f32 GetPlayerCollisionRadius(XObjChr* chr);
BOOL IsPlayerBlockingEvents(const XObjChr* player);
BOOL IsPlayerFlashingFromHit(XObjChr* chr);
BOOL IsPlayerStopped(const XObjChr* chr);
BOOL IsTumbleActionState(const XAction* act, s32 wanted);
BOOL LoadPlayerAttachmentAnimation(XObjChr*);
void OpenPlayerYesNoMenu(XObjChr* chr, s32 crossMask, s32 selectedIndex);
void ResetPlayerHeadOffset(XObjChr* chr);
void ResetPlayerPlug(XObjChr* chr);
void SelectPlayerEquipmentRing(XObjChr* chr, s32 selection);
void StopPlayerMotion(XObjChr* chr);
void ClosePlayerEquipmentMenu(XObjChr* chr, s32 result);
void DrawOXMenu(OXMenu* menu);
void DrawPointParticleDisplay(PointPtcl* ptcl, f32 row);
s32 FindPlayerSupportingFloor(XObjChr* chr, s32 group, s32 preferred);
// the first person eye of the player object
Vec GetPlayerFirstPersonEyePosition(XObjChr* chr);
s32 HandleEquipmentRingInput(OctaMenu* menu, BOOL active);
BOOL RestorePlayerHeldItem(XObjChr* chr);
// takes the player's facing on the Wii build: (player, hidden, rotY, 0.0f)
void SetPlayerEyeCameraJointsHidden(XObjChr* player, BOOL hidden, f32 rotY, f32 unused);
void SpawnPlayerPointParticles(XObjChr*, s32 type, s32 value);
void StartPointParticles(PointPtcl* ptcl, s32 type, s32 amount);
void UpdatePointParticleDisplay(PointPtcl* ptcl, u32 frames);
BOOL fn_800CDC08(XObjChr* player);
// the player's pad re-read, PLAYER->mPad.Update(0) on the GameCube
void fn_800CE48C(XObjChr* player);
void fn_800D1A8C(XObjChr* player, u32 frames);
void fn_800D1AF8(XObjChr* player, u32 frames);
void fn_800D1B64(XObjChr* player, u32 frames);
void fn_800D1BF0(XObjChr* player, u32 frames);
void fn_800E3AE4(XObjChr* chr, f32 frame);
// the player's world matrix
MtxP fn_800E59DC(XObjChr* chr);
void fn_800E7EA8(XObjChr* chr);
void fn_800E8140(XObjChr* player, f32 targetY, f32 targetX);
}

#endif
