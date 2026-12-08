// The player object's file, .text 0x800C9E84-0x800F48E0: its .rodata names it "xobj_chr.cpp",
// the GameCube's obja_chr.cpp. The functions come in the reverse of the GameCube's order.
// NONMATCHING: retail keeps Vec's assignment, three CVec constructors and nw4r::math::FSqrt out of
// line here, this build expands them; the destructor thunks at the end (0x800F48C8-0x800F48E0) are
// not emitted. The state checks call the action accessors above them, which -inline auto expands.
// The string pools differ: retail's (lbl_802DAA6C) is 0x25C bytes, ours 0x207. Both agree up to
// "carry_obj_nll"; retail goes on with "koshi_model", "null", "atari", "saki" and has four debug
// texts ours lacks, so no string reference matches, even where the offset is the same.
#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h"
#include "game/wii/xobjflags.h" // its AnimSfx needs the real nw4r::math, ahead of xobj.h's shim
#include "game/wii/attachmentvalues.h"
#include "game/wii/ringmenu.h"
#include "game/wii/xobj.h"
#include "game/wii/xobjchr.h"
#include "game/wii/xobjcamera.h"
#include "game/wii/cgame.h"
#include "game/wii/xobjattachment.h"
#include "game/wii/xchrmenu.h"
#include "game/wii/cpadact.h"
#include "game/wii/csound.h"
#include "game/wii/playeranimationdata.h"
#include "game/wii/playerturnstate.h"
#include "game/wii/pointptcl.h"
#include "game/wii/xact.h"
#include "game/wii/mapfloorhit.h"
#include "game/gmath.h"
#include "game/wii/globals.h"
#include "game/wii/cmdline.h"
#include "game/wii/xobjleticker.h"
#include "nw4r/math/math_arithmetic.h"
#include <math.h>
#include <cmath>
#include <stdlib.h>
#include "game/wii/inventory.h"
#include "game/wii/cprimitive.h"
#include "game/wii/cfont.h"
#include "game/wii/ctpl.h"
#include <string.h>
#include "game/wii/cpad.h"
#include "Dolphin/vec.h"
#include "revolution/mtx.h"
#include "game/wii/cgs.h"

extern CustomShadow gCustomShadow;
extern MEMAllocator gWiiPadAllocator;
extern "C" CVec fn_800E5A48(XObj* player);

static s32 sBlockedObstacleCount;

static inline bool TestStatus(const XObj* object, u64 mask)
{
	return (u8)((object->mStatus.mFlags & mask) != 0);
}

// out of battery: the battery is flat and the gauge on screen has run down to it
static inline bool IsStopped(const XObjChr* chr)
{
	return chr->mParams.mBattery <= 0.0f && InfoScrn_IsBatteryGaugeEmpty(&gGame.mInfoScrn);
}

// out of battery and slumped over
static inline bool IsDown(const XObjChr* chr)
{
	bool ret = false;
	if (IsPlayerStopped(chr)) {
		if (chr->mBatteryDrains != 0) {
			ret = true;
		}
	}
	return ret;
}

static inline bool IsEventHeld(const XObjChr* chr)
{
	bool ret = false;
	if (gGame.GetStatusFlags(0x40000000) && IsDown(chr)) {
		ret = true;
	}
	return ret;
}

static inline bool IsTumbling(const XObjChr* chr)
{
	return IsTumbleActionState(&chr->mTumble, 4) || IsTumbleActionState(&chr->mTumble, 5) || IsTumbleActionState(&chr->mTumble, 6);
}

static inline void SpinMarks(XObjChr& chr)
{
	for (int i = 0; i < 2; i++) {
		chr.mOXMenu.mMark[i].mSpin  = DEG2RAD * (rand() % 360);
		chr.mOXMenu.mMark[i].mTilt  = DEG2RAD * (rand() % 360);
		chr.mOXMenu.mMark[i].mScale = 0.5f;
	}
}

static inline u8 IsRopeState(const XObjChr* chr, s32 state)
{
	return chr->mRope.mState == state;
}

static inline Vec FirstEdgePoint(const XObj* object, s32 index, f32 height)
{
	const Vec& edge = object->mEdges[index].mFrom;
	Vec point       = { object->mMoveTranslate.x + edge.x, height, object->mMoveTranslate.z + edge.z };
	return point;
}

static inline Vec SecondEdgePoint(const XObj* object, s32 index, f32 height)
{
	const Vec& edge = object->mEdges[index].mTo;
	Vec point       = { object->mMoveTranslate.x + edge.x, height, object->mMoveTranslate.z + edge.z };
	return point;
}

static inline void FocusEquipmentRing(XObjChrMenu* menu)
{
	if (menu->mSel == 0) {
		menu->mAtc.mFocus       = 0;
		menu->mDrs.mFocus       = 1;
		menu->mDrs.mCursorIndex = -1;
	} else {
		menu->mAtc.mFocus       = 1;
		menu->mAtc.mCursorIndex = -1;
		menu->mDrs.mFocus       = 0;
	}
	PlayWiiSoundEffect(&gGame.mSound, 0xF3, 1.0f, 0.0f);
}

static inline void OpenMenus(XObjChr* chr)
{
	gGame.SetStatusFlags(0x400ULL);
	PlayWiiSoundEffect(&gGame.mSound, 0xF3, 1.0f, 0.0f);
	if (chr->mMenu.mSel == 0) {
		chr->mMenu.mAtc.Open(0);
		chr->mMenu.mDrs.Open(1);
	} else {
		chr->mMenu.mAtc.Open(1);
		chr->mMenu.mDrs.Open(0);
	}
}

// he stops where he is, and lets go of what he pushes
static inline void StopMoving(XObjChr* chr)
{
	chr->mMotion.mValue.Set(0.0f, 0.0f, 0.0f);
	chr->mMotion.mTarget.Set(0.0f, 0.0f, 0.0f);
	chr->mMotion.mSpeed.Set(0.0f, 0.0f, 0.0f);
	chr->mMoveRotate.Set(chr->mMoveTarget1);
	if (chr->mPush.mState != 0) {
		ReleasePushAction(&chr->mPush);
		chr->mPush.mState = 0;
		chr->SetAnim(17, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		chr->mIdleLoops = 3;
	}
}

// the y angle a direction faces
static inline f32 GetYAngle(const Vec& dir)
{
	return atan2(dir.x, dir.z);
}

// the ground type of a map triangle, 0 for none
static inline s32 GetMapTriangleFloorType(XObjMap* map, s32 tri)
{
	if (tri >= 0)
		return map->mTrigon.mTri[tri].mFloorType;
	return 0;
}

// events wait while he lies there out of battery
static inline bool IsEventBlocked(const XObjChr* chr)
{
	bool ret = false;
	if (IsEventHeld(chr) && IsTumbling(chr)) {
		ret = true;
	}
	return ret;
}

class EnvInfo;

struct PlayerFrameParticle {
	s32 mCode;
	Vec mTranslate;
	Vec mScale;
	Vec mRotate;
};
STATIC_ASSERT(sizeof(PlayerFrameParticle) == 0x28);

extern "C" {
f32 GetControlStickMagnitude(const CPadOne* pad);
s32 FindNearbyPlayerInteraction(XObjChr* player, f32 extraRadius);
f32 UpdatePlayerActions(XObjChr* player, u32 frames);
void UpdatePlayerActionAnimations(XObjChr* player, u32 frames);
void UpdatePlayerMovementAndContacts(XObjChr* player, u32 frames, f32 speed, f32 direction);
void UpdatePlayerBattery(XObjChr* player, u32 frames);
void UpdatePlayerHeadOffset(XObjChr* chr, u32 frames);
s32 GetPlayerGroundType(XObjChr* chr);
PlayerFrameParticle ProcessPlayerFrameEvents(XObj* object, FrameEventTime* time, const FrameEvent* table);
void UpdateSpiralTrail(SuitChangeEffect* trail, u32 frames);
void UpdatePlayerLocomotionAnimation(XObjChr* player, s32 anim, CObj* model, u32 frames, f32 frame, f32 end);
void UpdatePlayerLookAtObjects(XObjChr* player, u32 frames);
extern s32 gSpecialSuitSpawnIds[];
BOOL LoadPlayerSuitItem(XObjChr* player);
void ApplyPlayerSuit(XObjChr* player);
void UpdatePlayerSuitChange(XObjChr* player);
extern PointPtcl gPointParticlePool[10];
extern PointPtcl* gPointParticleSlots[10];
extern s32 gRefreshRate;
extern s32 gScreenSafeLeft;
extern s32 gScreenSafeTop;
void SpawnPlayerDust(XObjChr* chr, CVec* position);
f32 fn_800E32B8(XObjChr* chr, s32 anim);
f32 fn_800D1740(f32 value);
f32 fn_800D1764(const XObjChr* chr, s32 index);
s32 GetPlayerPlugConnection(const XObjPlug* plug);
CVec* GetPlayerPlugCordPull(XObjPlug* plug);
void ScaleVectorInPlace(Vec* value, f32 scale);
s32 GetCharacterObjectApproachResult(XObj* chr, XObj* object);
u32 GetObjectMarkerOverride(XObj* object);
u32 GetMaskedObjectMarkerOverride(XObj* object, u32 mask);
Vec GetFloorExtent(XObjFloor* const* floors, s32 index);
Vec GetFloorCenterOffset(XObjFloor* const* floors, s32 index);
void fn_800DB958(XObjMap* map, XObjMapHit* hit, Vec* out);
void TryStartObjectEvent(CGame* game, const void* script, XObj* owner, s16 first, s16 second);
void UpdatePlayerAttachmentRequest(XObjChr* chr, f32* weight);
void DrawPlayerLookMarker(XObjChrLook* look);
XObj* GetGameObjectByIndex(const CGame* game, s32 index);
BOOL IsObjectLiftable(const XObj* object);
BOOL IsObjectClimbableLedge(const XObj* object);
BOOL IsObjectLadder(const XObj* object);
BOOL IsObjectRope(const XObj* object);
BOOL IsObjectPushable(const XObj* object);
void ReleasePlayerLiftTarget(XObjChr* chr);
void SetHangActionState(XAction* act, s32 state);
void SetPlayerActionTarget(XAction* action, XObj* target);
void SetPlayerActionState(XAction* action, s32 state);
void SetPushActionState(XAction* act, s32 state);
void SetPushTargetState(XAction* act, s32 value);
void SetCopterActionState(XAction* action, s32 state);
BOOL IsPositionBehindObject(void*, const Vec* pos, XObj* object);
f32 GetHeadingBetweenPositions(const Vec* from, const Vec* to);
f32 WrapPlayerActionAngle(f32 angle);
void SetObjectVectorTarget(CObjVec* value, const Vec& target);
// the action state tests are functions in retail on both consoles (lift 0x800CCD68, push 0x800CCE4C, tumble
// 0x800D153C, the rest 0x800D16B4-0x800D1740); as in the GameCube code the copter, jump, ladder and rope tests
// read the state inline, and their out-of-line copies (0x800D16C8-0x800D1714) are not written out
BOOL IsLiftActionState(const XAction* act, s32 wanted);
BOOL IsHangActionState(const XAction* act, s32 wanted);
BOOL IsPushActionState(const XAction* act, s32 wanted);
BOOL IsPopperActionState(const XAction* act, s32 wanted);
BOOL IsRadarActionState(const XAction* act, s32 wanted);
BOOL fn_800CDDAC(const XObj* object);
s32 GetObjectCategory(const XObj* object);

// the markers the object shows: what the player can do there, or the object's own set when its placement has one
static u32 GetInteractionMarkers(XObj* object, u32 available, u32 allowed)
{
	u32 markerOverride = GetObjectMarkerOverride(object);
	u32 markers        = markerOverride == 0x80000000 ? available : markerOverride;
	return markers & allowed;
}

// one of his tools is out
static inline BOOL IsToolOut(XObjChr* chr, s16 item)
{
	switch (item) {
	case 0x10:
		return IsCarryingToothbrush(&chr->mLift);
	case 0x16:
		return IsCarryingMug(&chr->mLift);
	case 0x15:
		return IsCarryingSpoon(&chr->mLift);
	default:
		return IsCarryingSquirter(&chr->mLift);
	}
}

// he can use the tool, he has it or it is out
// NONMATCHING: retail sets the flag to 1 and clears it to 0 behind two branches (0x800E85A0, 0x800E85D8), as GameCube
// retail does (0x8009C3C4, 0x8009C3F0); the build computes the || without branches
static inline s32 CanUseTool(XObjChr* chr, s16 item)
{
	return FindOwnedInventoryItemIndex(chr->mParams.mInventory.mItems, item) >= 0 || IsToolOut(chr, item);
}

// which of his tools he can use, he has them or one of them is going; the
// GameCube's UpdateAttachmentAvailability, only ever inlined here on the Wii
static inline void UpdateAttachmentAvailability(AttachmentValues* values)
{
	XObjChr* chr = gGame.GetPlayer();
	values->SetCount(4, CanUseTool(chr, 0x10));
	values->SetCount(6, CanUseTool(chr, 0x16));
	values->SetCount(5, CanUseTool(chr, 0x15));
	values->SetCount(7, CanUseTool(chr, 0x38));
	values->SetCount(8, FALSE);
}

static inline void UpdateAttachmentCounts(AttachmentValues* values)
{
	if (IsGlobalDataLoaded()) {
		SetAttachmentCountById(
		    values, 1, gCmdLineArgs.mCopterLevelOverride != 0 ? gCmdLineArgs.mCopterLevelOverride - 1 : GetStartingAttachmentLevel(0));
		SetAttachmentCountById(
		    values, 2, gCmdLineArgs.mPopperLevelOverride != 0 ? gCmdLineArgs.mPopperLevelOverride - 1 : GetStartingAttachmentLevel(1));
		SetAttachmentCountById(
		    values, 3, gCmdLineArgs.mRadarLevelOverride != 0 ? gCmdLineArgs.mRadarLevelOverride - 1 : GetStartingAttachmentLevel(2));
	} else {
		SetAttachmentCountById(values, 1, gCmdLineArgs.mCopterLevelOverride != 0 ? gCmdLineArgs.mCopterLevelOverride - 1 : 0);
		SetAttachmentCountById(values, 2, gCmdLineArgs.mPopperLevelOverride != 0 ? gCmdLineArgs.mPopperLevelOverride - 1 : 0);
		SetAttachmentCountById(values, 3, gCmdLineArgs.mRadarLevelOverride != 0 ? gCmdLineArgs.mRadarLevelOverride - 1 : 0);
	}
}

static inline void RefreshAttachmentMenuEntries(AttachmentValues* values)
{
	UpdateAttachmentCounts(values);
	UpdateAttachmentAvailability(values);
}

static inline void InitializeAttachmentMenuEntries(AttachmentValues* values)
{
	values->mEntries[0].mId = 1;
	values->mEntries[1].mId = 2;
	values->mEntries[2].mId = 3;
	values->mEntries[3].mId = 4;
	values->mEntries[4].mId = 5;
	values->mEntries[5].mId = 6;
	values->mEntries[6].mId = 7;
	values->mEntries[7].mId = 8;
	RefreshAttachmentMenuEntries(values);
}

static inline void ResetRingMode(OctaMenu& ring)
{
	ring.mOpen                  = 0;
	ring.mCursorIndex           = 0;
	ring.mMenuType              = gCmdLineArgs.mAttachmentMenuType;
	ring.mFocus                 = 0;
	ring.mKeepPointedItemOnOpen = 0;
	ring.mHeadTurn              = NAN;
}

// the suit-change spiral, the GameCube's gPlayerSuitChangeEffect
extern SuitChangeEffect lbl_8045BBD0;
extern "C" void fn_800F2CF4(SuitChangeEffect* trail); // starts the suit-change spiral
void DrawSpiralTrail(SuitChangeEffect* trail, const CVec& origin);

// the delay the suit change keeps the old suit's resources around, the GameCube's
// gPlayerSuitChangeTimer; the Wii resets it to 0.0f and waits on the file itself
static f32 gPlayerSuitChangeTimer;

static inline void ClearRingHighlights(OctaMenu& ring)
{
	ring.mOpen = 0;
	ring.mFade = 0.0f;
	for (s32 i = 0; i < 8; ++i)
		ring.mItems[i].mHighlight = 0.0f;
}

/**
 * @note Address: 0x800C9E84
 * @note Size: 0x1358
 */
// NONMATCHING: same call set; look/menu temporary store order and saved-GPR allocation differ, retail
// clamps the ring's menu type to 3 (0x800CAD50), and the inlined CanUseTool chains differ (see CanUseTool)
void XObjChr::InitializeObject()
{
	XObj::InitializeObject();
	mLook.mActive = FALSE;
	mLook.mMode   = -1;
	mLook.mObject = NULL;
	Vec zero      = { 0.0f, 0.0f, 0.0f };
	mLook.mOffset = zero;
	mLook.mPulse = mLook.mPhase = mLook.mFade = 0.0f;
	mLoadStep                                 = 0;
	mPlug.InitializeObject();
	mCopterObj.InitializeObject();
	mPopperObj.InitializeObject();
	mRadarObj.InitializeObject();
	mOXObj.InitializeObject();
	InitializeAttachmentMenuEntries(&mAttachments);
	mMenu.mAtc.mChr = this; // the ring defaults first; retail then stores the row offset and first item again
	ResetRingMode(mMenu.mAtc);
	mMenu.mAtc.mRowOffset               = 0.0f;
	mMenu.mAtc.mFirstVisibleItem        = 0;
	mMenu.mAtc.mPendingFirstVisibleItem = -1;
	mMenu.mAtc.mLastPointedItem         = 3;
	mMenu.mAtc._10                      = -1.0f;
	mMenu.mAtc.mItems[0].mType          = 1;
	mMenu.mAtc.mItems[1].mType          = 2;
	mMenu.mAtc.mItems[2].mType          = 3;
	mMenu.mAtc.mItems[3].mType          = 4;
	mMenu.mAtc.mItems[4].mType          = 6;
	mMenu.mAtc.mItems[5].mType          = 5;
	mMenu.mAtc.mItems[6].mType          = 7;
	mMenu.mAtc.mItems[7].mType          = 8;
	mMenu.mAtc.mRowOffset               = -1.5f;
	mMenu.mAtc.mFirstVisibleItem        = 4;
	mMenu.mDrs.Init(this);
	mMenu.mPrevSel         = 0;
	mMenu.mSel             = 0;
	mOXMenu.mChr           = this;
	mOXMenu.mLoadStep      = 0;
	mOXMenu.mSelectedIndex = 0;
	mOXMenu._10            = -1;
	for (s32 i = 0; i < 9; ++i) {
		mSuits.mObjects[i].InitializeObject();
		mSuits.mObjects[i].mOwner = this;
		mSuits.mParts[i].InitializeObject();
		mSuits.mParts[i].mOwner = &mSuits.mObjects[i];
	}
	mOwner = this;
	// he may blink in every anim but these
	for (s32 i = 0; i < 0x167; ++i) {
		mBlinkAnims[i] = 1;
	}
	mBlinkAnims[356] = 0;
	mBlinkAnims[353] = 0;
	mBlinkAnims[352] = 0;
	mBlinkAnims[345] = 0;
	mBlinkAnims[337] = 0;
	mBlinkAnims[331] = 0;
	mBlinkAnims[328] = 0;
	mBlinkAnims[324] = 0;
	mBlinkAnims[323] = 0;
	mBlinkAnims[320] = 0;
	mBlinkAnims[319] = 0;
	mBlinkAnims[316] = 0;
	mBlinkAnims[311] = 0;
	mBlinkAnims[308] = 0;
	mBlinkAnims[307] = 0;
	mBlinkAnims[306] = 0;
	mBlinkAnims[305] = 0;
	mBlinkAnims[300] = 0;
	mBlinkAnims[299] = 0;
	mBlinkAnims[293] = 0;
	mBlinkAnims[270] = 0;
	mBlinkAnims[269] = 0;
	mBlinkAnims[266] = 0;
	mBlinkAnims[259] = 0;
	mBlinkAnims[258] = 0;
	mBlinkAnims[246] = 0;
	mBlinkAnims[245] = 0;
	mBlinkAnims[244] = 0;
	mBlinkAnims[243] = 0;
	mBlinkAnims[242] = 0;
	mBlinkAnims[241] = 0;
	mBlinkAnims[238] = 0;
	mBlinkAnims[237] = 0;
	mBlinkAnims[236] = 0;
	mBlinkAnims[234] = 0;
	mBlinkAnims[232] = 0;
	mBlinkAnims[231] = 0;
	mBlinkAnims[230] = 0;
	mBlinkAnims[229] = 0;
	mBlinkAnims[228] = 0;
	mBlinkAnims[223] = 0;
	mBlinkAnims[222] = 0;
	mBlinkAnims[212] = 0;
	mBlinkAnims[211] = 0;
	mBlinkAnims[210] = 0;
	mBlinkAnims[192] = 0;
	mBlinkAnims[187] = 0;
	mBlinkAnims[186] = 0;
	mBlinkAnims[175] = 0;
	mBlinkAnims[174] = 0;
	mBlinkAnims[173] = 0;
	mBlinkAnims[171] = 0;
	mBlinkAnims[170] = 0;
	mBlinkAnims[169] = 0;
	mBlinkAnims[167] = 0;
	mBlinkAnims[161] = 0;
	mBlinkAnims[156] = 0;
	mBlinkAnims[153] = 0;
	mBlinkAnims[151] = 0;
	mBlinkAnims[143] = 0;
	mBlinkAnims[83]  = 0;
	mBlinkAnims[76]  = 0;
	mBlinkAnims[71]  = 0;
	mBlinkAnims[68]  = 0;
	mBlinkAnims[67]  = 0;
	mBlinkAnims[65]  = 0;
	mBlinkAnims[54]  = 0;
	mBlinkAnims[53]  = 0;
	mBlinkAnims[14]  = 0;
	mBlinkAnims[7]   = 0;
	mBlinkAnims[6]   = 0;
	mBlinkAnims[5]   = 0;
	mBlinkAnims[2]   = 0;
	mBlinkAnims[1]   = 0;
	ResetForNewGame();
	m_pRoot = nw4r::g3d::ScnRoot::Construct(&gWiiPadAllocator, NULL, 8, 8, 8, 8);
	NW4R_ASSERT_PTR_FILELINE(__FILE__, 0x8B, m_pRoot);
}

// _154, the GameCube's XObjChr::ResetObjectState: the player state, his actions,
// the embedded objects, the menus and the pools all go back to their defaults
// NONMATCHING: retail keeps this in r30 and gPointParticlePool's base in r31 from the prologue,
// deriving gPointParticleSlots and lbl_8045BBD0 from it; this build reloads each base
void XObjChr::ResetObjectState()
{
	XObj::ResetObjectState();
	vf28C(0);
	mMotion.Reset(0.0f, 0.0f, 0.0f);
	for (u32 i = 0; i < ARRAY_SIZE(mStick); ++i)
		mStick[i] = 0.0f;
	mActionObjectIndex = mHitObjectIndex = -1;
	mPreviousContactObject = mFloorContactObjects[2] = mFloorContactObjects[0] = mFloorContactObjects[1] = -1;
	mLastContactFloorIndex                                                                               = -1;
	mNearDistance                                                                                        = 2.0f;
	mLetickerIndex                                                                                       = -1;
	_0A70                                                                                                = 0;
	mLiftPlugFlags &= ~0x80;
	mPressTimer = mAPressed = 0;
	mIdleLoops              = 0;
	mIdleTimer              = 0.0f;
	mFlashTimer = mFlashCount = 0;
	mHitStrength              = 0.0f;
	mMoveSpeedScale           = 1.0f;
	mHang.Init(this);
	mHang.mStickAway = FALSE;
	mJump.Init(this);
	mJump.mStrength = mJump.mTargetStrength = 0.0f;
	mLadder.Init(this);
	mLadder.mBPressed = FALSE;
	mRope.Init(this);
	mPush.Init(this);
	mTumble.Init(this);
	mCopter.Init(this);
	mCopter.mTime = gRefreshRate;
	InitializePlayerPopperAction(&mPopper, this);
	InitRadarAction(&mRadar, this);
	_969C             = 0;
	mFrameTime.mFrame = mFrameTime.mLastFrame = -1.0f;
	mBlinkWait                                = 0;
	mBlinkFrame                               = 0;
	fn_800C659C(&mEyeAimRecord, this);
	fn_800C659C(&mHeadAimRecord, this);
	mLook.mActive = FALSE;
	mLook.mMode   = -1;
	mLook.mObject = NULL;
	Vec zero      = { 0.0f, 0.0f, 0.0f };
	mLook.mOffset = zero;
	mLook.mPulse = mLook.mPhase = mLook.mFade = 0.0f;
	mLook.mObject                             = this;
	mAttachmentRequest                        = -1;
	mNextClimbType = mClimbType = mScriptAttach = mAttachmentStep = 0;
	mFallDistance                                                 = 0.0f;
	mCameraTarget[0] = mCameraTarget[1] = mCameraTarget[2] = NAN;
	mCameraTargetMargin = mCameraTargetMarginSetting = 1.0f;
	mHeldMoveAngle = mMoveAngle = mHeldStickAngle = NAN;
	mBatteryWarningFrames                         = 0;
	mBatteryWarningAngle = mBatteryWarningFade = 0.0f;
	mGaugeTarget                               = NULL;
	mGaugeTime                                 = 0.0f;
	mPlug.ResetObjectState();
	mCopterObj.ResetObjectState();
	mPopperObj.ResetObjectState();
	mRadarObj.ResetObjectState();
	mOXObj.ResetObjectState();
	for (s32 i = 0; i < 9; ++i)
		mSuits.mObjects[i].ResetObjectState();
	mWalkHeading = NAN;
	ClearRingHighlights(mMenu.mAtc);
	ClearRingHighlights(mMenu.mDrs);
	mMenu.mTargetY = mMenu.mCursorY = mMenu.mFade = 0.0f;
	mOXMenu.mStarted                              = FALSE;
	mOXMenu._10                                   = -1;
	mOXMenu.mFade                                 = 0.0f;
	mOnGround                                     = 0;
	mStatus.mFlags &= ~0x800000ULL;
	InitParticlePool(&mDust.mPtcl, mDust.mPtcls, sizeof(mDust.mPtcls[0]), ARRAY_SIZE(mDust.mPtcls));
	for (s32 i = 0; i < 10; ++i) {
		PointPtcl& p = gPointParticlePool[i];
		GetHudPointParticleOrigin(&gGame.mInfoScrn, &p.mStartY, &p.mStartX);
		p.burst.mState = p.display.mState = 0;
		gPointParticleSlots[i]            = NULL;
	}
	lbl_8045BBD0.Reset();
	mGroundType = 0;
	_1C9A8.x    = 0.0f;
	_1C9A8.y    = 0.0f;
	_1C9A8.z    = 0.0f;
	_1C9B8[0] = _1C9B8[1] = _1C9B8[2] = _1C9C4[0] = _1C9C4[1] = 0.0f;
	mEyeAim.mValue.Set(0.0f, 0.0f, 0.0f);
	mEyeAim.mTarget.Set(0.0f, 0.0f, 0.0f);
	mEyeAim.mSpeed.Set(0.0f, 0.0f, 0.0f);
	mHeadOffset      = 5.0f;
	mHeadOffsetReady = FALSE;
	mActor[0].Reset();
}

// NONMATCHING: retail stores the five suit words left to right from mLoadStep, the chained
// assignment stores them right to left; retail clamps each ring's menu type to 3 (0x800CC0C4, 0x800CC10C);
// the inlined CanUseTool chains differ (see CanUseTool)
/**
 * @note Address: 0x800CB1DC
 * @note Size: 0x10B8
 */
void XObjChr::ResetForNewGame()
{
	ResetPlayerStats(&mParams);
	mAttachment           = 0;
	mLiftPlugFlags        = gCmdLineArgs.mLiftPlugFlags;
	mAttachmentActionType = gCmdLineArgs.mAttachmentActionType;
	mToolActionType       = gCmdLineArgs.mToolActionType;
	vf290(FALSE);
	InitializePlayerLiftAction(&mLift, this);
	mPlug.ResetForNewGame();
	mCopterObj.ResetForNewGame();
	mPopperObj.ResetForNewGame();
	mRadarObj.ResetForNewGame();
	mOXObj.ResetForNewGame();
	mSuits.mLoadStep = mSuits.mChangeStep = mSuits.mRequested = mSuits.mCurrent = mSuits.mSpecial = 0;
	for (s32 i = 0; i < 9; ++i) {
		mSuits.mObjects[i].ResetForNewGame();
	}
	ApplyPlayerSuit(this);
	mPad.mReset = TRUE;
	RefreshAttachmentMenuEntries(&mAttachments);
	ResetRingMode(mMenu.mAtc);
	ResetRingMode(mMenu.mDrs);
	mMenu.mPrevSel         = 0;
	mMenu.mSel             = 0;
	mOXMenu.mLoadStep      = 0;
	mOXMenu.mSelectedIndex = 0;
	mOXMenu._10            = -1;
	_1C97C                 = 0;
	mSavedTarget           = -1;
	mPendingTarget         = NULL;
	mBatteryDrains         = TRUE;
	mSquirterContent       = 0;
	mItemTintWord          = -1;
	for (s32 i = 0; i < 10; ++i) {
		PointPtcl& p = gPointParticlePool[i];
		GetHudPointParticleOrigin(&gGame.mInfoScrn, &p.mStartY, &p.mStartX);
		p.display.mState = 0;
		p.burst.mState   = 0;
	}
	lbl_8045BBD0.Reset();
	RestoreControl();
}

void SetVectorComponents(CVec* value, f32 x, f32 y, f32 z)
{
	value->Set(x, y, z);
}

void ClearObjectStatusFlags(XObj* object, u64 mask)
{
	object->mStatus.mFlags &= ~mask;
}

// the attachment goes away: its sounds stop, its object hides, and the actions and
// the carried object all reset; the GameCube's ResetPlayerAttachment (obja_chr.cpp).
// On the Wii the put-away is shared with the attachment switch, so the lift's early
// states keep the held item from jumping straight back into the inventory
// NONMATCHING: retail evaluates the lift-state test through nested bool inlines (each
// level clamped to a byte) that are not recovered; this plain test folds them
void ResetPlayerAttachment(XObjChr* chr, s32 nextAnimation)
{
	switch (chr->GetAttachment()) {
	case 1:
		if (IsWiiSfxPlaying(&gGame.mSound, 0x75)) {
			StopWiiSfx(&gGame.mSound, 0x75, 0.0f);
		}
		chr->mCopterObj.Hide();
		break;
	case 2:
		if (IsWiiSfxPlaying(&gGame.mSound, 0x1F3)) {
			StopWiiSfx(&gGame.mSound, 0x1F3, 0.0f);
		}
		if (IsWiiSfxPlaying(&gGame.mSound, 0x1F8)) {
			StopWiiSfx(&gGame.mSound, 0x1F8, 0.0f);
		}
		chr->mPopperObj.Hide();
		chr->vf290(FALSE);
		ResetPopperCharge(&chr->mPopper.mCharge);
		break;
	case 3:
		if (IsWiiSfxPlaying(&gGame.mSound, 0x1F9)) {
			StopWiiSfx(&gGame.mSound, 0x1F9, 0.0f);
		}
		if (IsWiiSfxPlaying(&gGame.mSound, 0x1FA)) {
			StopWiiSfx(&gGame.mSound, 0x1FA, 0.0f);
		}
		if (IsWiiSfxPlaying(&gGame.mSound, 0x1FB)) {
			StopWiiSfx(&gGame.mSound, 0x1FB, 0.0f);
		}
		chr->mRadarObj.Hide();
		break;
	case 4:
	case 5:
	case 6:
	case 7:
	default:
		if (chr->mLift.mTarget != NULL) {
			if (chr->mLift.mTarget->GetPool() == 8) {
				if (!((chr->mLift.mState == 1 || chr->mLift.mState == 2 || chr->mLift.mState == 3) && chr->mLift._AC)) {
					SetOrAddInventoryItemCount(&gGame.GetPlayer()->mParams.mInventory, chr->mLift.mTarget->GetItem(), 1, TRUE);
					((XObjItem*)chr->mLift.mTarget)->SetFlag();
				}
			}
			if (chr->mLift.mTarget->GetPool() != 24) {
				// the Wii schedules the release over two frames; the GameCube called Release here
				chr->mLift.mTarget->mStatus.mFlags &= ~0x10000ULL;
				chr->mLift.mTarget->mReleaseCountdown = 2;
			}
		}
		break;
	}
	ResetPlayerLiftAction(&chr->mLift);
	chr->mHang.Reset();
	ResetPlayerJumpAction(&chr->mJump);
	chr->mLadder.Reset();
	chr->mRope.Reset();
	ReleasePushAction(&chr->mPush);
	ResetTumbleAction(&chr->mTumble);
	chr->mCopter.Reset();
	chr->mPopper.Reset();
	ResetPlayerRadarAction(&chr->mRadar);
	chr->mAttachment             = 0;
	chr->mAttachmentRequest      = -1;
	chr->mAttachmentStep         = 0;
	chr->mScriptAttach           = 0;
	chr->mClimbType              = 0;
	chr->mNextClimbType          = 0;
	chr->mHitObjectIndex         = -1;
	chr->mActionObjectIndex      = -1;
	chr->mFloorContactObjects[2] = -1;
	if (nextAnimation >= 0) {
		chr->SetAnim(nextAnimation, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
	}
	chr->mFallDistance = 0.0f;
	InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 0);
	InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 1);
	InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 2);
	InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 3);
}

XSound* GetGameSound(CGame* game)
{
	return &game->mSound;
}

BOOL HasPlayerActionTarget(const XAction* action)
{
	return action->mTarget != NULL;
}

s32 GetObjectCategory(const XObj* object)
{
	return object->GetCategory();
}

XObj* GetPlayerActionTarget(const XAction* action)
{
	return action->mTarget;
}

BOOL IsLiftActionState(const XAction* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

s32 GetObjectPlacementParam(const XObj* object, s32 index)
{
	const s32* entries = &object->mPlacementParam0;
	return entries[index];
}

// stops him where he stands
// NONMATCHING: retail loads the rotation target into f1-f3 the other way round
void StopPlayerMotion(XObjChr* chr)
{
	StopMoving(chr);
}

CVec* GetObjectVectorTarget(CObjVec* value)
{
	return &value->mTarget;
}

BOOL IsPushActionState(const XAction* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

void SetPushActionState(XAction* act, s32 state)
{
	act->mState = state;
}

// _158, the GameCube's XObjChr::LoadFromPlacement: the stage load runs one step a frame.
// The Wii model's head joints come out of the scene graph by name, the attachments mount on
// world matrices instead of joint paths, and his two status textures and the suit-change
// sound actor are made here; the GameCube's pose samples, O/X marks and idle joints are gone
// NONMATCHING: same call set and control flow; retail colours six callee-saves (r26-r31: this in
// r30, the string base in r28, the new actor's manager and vtable halves in r26/r27/r28/r29),
// ours three, and retail materializes the case-0 'placed' bool at the merge where ours keeps it
// in r29. The string loads differ only through the string pool (top of the file)
BOOL XObjChr::LoadFromPlacement(const CoordInfo& info)
{
	// Each ready model falls through to the next load. A pending one resumes at the same step.
	switch (mLoadStep) {
	case 0: {
		BOOL placed = XObj::LoadFromPlacement(info);
		if (placed && mObject.m_pScnMdl != NULL) {
			mHeadNodes[0] = GetResNode("second_null");
			mHeadNodes[1] = GetResNode("head_chn");
			mHeadNodes[2] = GetResNode("head_cap");
			mHeadNodes[3] = GetResNode("l_mabuta_down");
			mHeadNodes[4] = GetResNode("l_mabuta_up");
			mHeadNodes[5] = GetResNode("r_mabuta_down");
			mHeadNodes[6] = GetResNode("r_mabuta_up");
			mObject.m_pScnMdl->EnableScnObjCallbackExecOp(nw4r::g3d::ScnObj::EXECOP_CALC_WORLD);
		}
		if (!placed)
			break;
		mStatus.mFlags |= 0x200000000000ULL;
		mBlinkWait  = 0;
		mBlinkFrame = 0;
		mObject.m_blend.m_pBlend->UseQuaternionBlend(true);
		mObject.m_blend.m_pBlend->UseAccurateScaleBlend(true);
		++mLoadStep;
	}
	case 1: // the plug
		if (mPlug.LoadFromPlacement(CoordInfo(GetSpawnData(15)))) {
			++mLoadStep;
		} else {
			break;
		}
	case 2: // the copter
		if (mCopterObj.LoadFromPlacement(CoordInfo(GetSpawnData(17)))) {
			mCopterObj.SetParent(GetWorldMtx("head"), TRUE);
			++mLoadStep;
		} else {
			break;
		}
	case 3: // the popper
		if (mPopperObj.LoadFromPlacement(CoordInfo(GetSpawnData(18)))) {
			mPopperObj.SetParent(GetWorldMtx("l_arm_chn"), TRUE);
			++mLoadStep;
		} else {
			break;
		}
	case 4: // the radar
		if (mRadarObj.LoadFromPlacement(CoordInfo(GetSpawnData(19)))) {
			mRadarObj.SetParent(GetWorldMtx("head"), TRUE);
			++mLoadStep;
		} else {
			break;
		}
	case 5: // the O/X mark attachment; a Japan-only game always loads entry 20
		if (mOXObj.LoadFromPlacement(CoordInfo(GetSpawnData(20)))) {
			mOXObj.SetParent(GetWorldMtx("head"), TRUE);
			++mLoadStep;
		} else {
			break;
		}
	case 6:
		// the GameCube's other editions loaded the two O/X menu marks here, in their own steps
		++mLoadStep;
	case 7: // the suit parts the stage itself provides
		if (mSuits.mParts[3].LoadFromPlacement(CoordInfo(GetSpawnData(36)))) {
			++mLoadStep;
		} else {
			break;
		}
	case 8:
		if (mSuits.mParts[6].LoadFromPlacement(CoordInfo(GetSpawnData(37)))) {
			++mLoadStep;
		} else {
			break;
		}
	case 9: {
		u32 flags[] = { mStatus.mFlags & 0x800000, mStatus.mFlags & 0x200000, mStatus.mFlags & 0x40, mStatus.mFlags & 0x20000,
			            mStatus.mFlags & 0x400000 };
		ApplyMaterialPresets(flags);
		if ((mStatus.mFlags & 0x01000000) && IsStageDataLoaded()) {
			vf1A8(GetEnvData()[9] / 100.0f); // env slot 9 is the light level in percent
		}
		++mLoadStep;
	}
	case 10: // his two status textures, out of the global tpl's palette
		gGame.mTpl.mTex.Init(&gGame.mTpl.mPalette->descriptorArray[123], 0);
		mTex[0] = gGame.mTpl.mTex;
		gGame.mTpl.mTex.Init(&gGame.mTpl.mPalette->descriptorArray[124], 0);
		mTex[1] = gGame.mTpl.mTex;
		++mLoadStep;
	case 11:
		++mLoadStep;
	case 12:
		if (GetAttachment() == 1) {
			ShowIdlePlayerCopter(&mCopterObj);
		} else if (GetAttachment() == 2) {
			mPopper.mState = 3;
		} else if (GetAttachment() == 3) {
			ShowIdlePlayerRadar(&mRadarObj);
		}
		++mLoadStep;
		break;
	case 13: // the suit change's sound actor
		mActor[0].Create();
		++mLoadStep;
	}
	if (mLoadStep > 0xD) {
		mStatus.mFlags |= 0x40000ULL;
		mLoadStep = 0;
		return TRUE;
	}
	return FALSE;
}

void SetObjectStatusFlags(XObj* object, u64 mask)
{
	object->mStatus.mFlags |= mask;
}

u64 GetMaskedObjectStatus(const XObj* object, u64 mask)
{
	return mask & object->mStatus.mFlags;
}

BOOL IsPlayerAttachmentEquipped(const XObjChr* chr, s32 wanted)
{
	return (u8)(wanted == chr->GetAttachment());
}

// the attachment's animation is part of the player's own files here, so there's nothing to wait for
BOOL LoadPlayerAttachmentAnimation(XObjChr*)
{
	return TRUE;
}

// the GameCube's SuitFadeFinished: the fade SetColor queues is done once the second color
// step's speed ran out; the Wii keeps the pair inside the animation queue
static inline bool SuitFadeFinished(const XObjChr* player)
{
	const Vec& speed = player->mAnmQueue.mColorStep[1].mSpeed;
	return speed.x == 0.0f && speed.y == 0.0f && speed.z == 0.0f;
}

// the queued suit change, one call a frame: flashes him white, swaps the worn suit for the
// requested one, mounts the attachments back on his joints and fades back to its tint.
// The GameCube's UpdatePlayerSuitChange; on the Wii its RemovePlayerSuit work is inlined and
// the suit's own animation file is a CJArchive instead of a CJAnim
// _0x500, the GameCube's UpdatePlayerSuitChange: fades to white, starts the spiral, frees
// the old suit and its animation file, loads the new one through LoadPlayerSuitItem, then
// ApplyPlayerSuit and fades back. Step 3 commits mCurrent=mRequested and drops through 4->5
// NONMATCHING: retail works the suit base (+0x10000) out again in each step, the suits reference
// keeps it in a saved register; the string loads differ through the string pool (top of the file)
void UpdatePlayerSuitChange(XObjChr* player)
{
	PlayerSuits& suits = player->mSuits;
	switch (suits.mChangeStep) {
	case 1:
		player->SetColor(2, 255, 255, 255, 0.5f);
		fn_800F2CF4(&lbl_8045BBD0);
		PlayWiiSoundEffect(&gGame.mSound, 0xB2, 1.0f, 0.0f);
		++suits.mChangeStep;
		break;
	case 2:
		if (SuitFadeFinished(player)) {
			++suits.mChangeStep;
		}
		break;
	case 3:
		if (suits.mCurrent != 0) {
			s32 anim  = player->GetAnimId();
			f32 frame = player->GetAnimFrame();
			player->ClearAnim();
			player->mCopterObj.SetParent(player->GetWorldMtx("head"), FALSE);
			player->mPopperObj.SetParent(player->GetWorldMtx("l_arm_chn"), FALSE);
			player->mRadarObj.SetParent(player->GetWorldMtx("head"), FALSE);
			player->mOXObj.SetParent(player->GetWorldMtx("head"), FALSE);
			if (suits.mObjects[suits.mCurrent].mStatus.mFlags & 1ULL) {
				if (player->GetAttachment() == 2) {
					suits.mObjects[suits.mCurrent].vf290(FALSE);
				}
				suits.mObjects[suits.mCurrent].ClearAnim();
				suits.mObjects[suits.mCurrent].Release();
			}
			if (player->mSuitAnim.mAnm.mFile.IsLoaded()) {
				player->mSuitAnim.mAnm.Release(TRUE);
				player->mSuitAnim.mAnm.mFile.Close();
			}
			player->SetAnim(anim, TRUE, frame, 1.0f, 1.0f, 15.0f);
			player->SetColor(2, 255, 255, 255, 0.0f);
		}
		suits.mLoadStep = 1;
		suits.mCurrent  = suits.mRequested;
		++suits.mChangeStep;
		gPlayerSuitChangeTimer = 0.0f;
		// fall through
	case 4:
		gPlayerSuitChangeTimer -= 2.0f;
		if (gPlayerSuitChangeTimer <= 0.0f) {
			gPlayerSuitChangeTimer = 0.0f;
		}
		if (!LoadPlayerSuitItem(player) || gPlayerSuitChangeTimer != 0.0f) {
			break;
		}
		++suits.mChangeStep;
		// fall through
	case 5: {
		ApplyPlayerSuit(player);
		player->SetColor(2, 255, 255, 255, 0.0f);
		player->SetColor(2, 0, 0, 0, 0.5f);
		const Vec& tint = player->mAnmQueue.mColorStep[0].mValue;
		u32 color       = ((u32)tint.x << 24) | ((u32)tint.y << 16) | ((u32)tint.z << 8);
		player->SetColor(0, color >> 24, color >> 16, color >> 8, 0.0f);
		++suits.mChangeStep;
		break;
	}
	case 6:
		if (SuitFadeFinished(player)) {
			suits.mChangeStep = 0;
		}
		break;
	}
}

BOOL fn_800CDDAC(const XObj* object)
{
	return (object->mStatus.mFlags & 1) != 0;
}

// the player's suit step of the stage setup: puts on the suit the save asked for, TRUE once it is on
// NONMATCHING: retail works the suit base (+0x10000) out again after the load call, the suits
// reference keeps it in a saved register
BOOL fn_800CDC08(XObjChr* player)
{
	PlayerSuits& suits = player->mSuits;
	if (suits.mLoadStep == 0) {
		suits.mLoadStep = 1;
	}
	if (suits.mCurrent != suits.mRequested) {
		suits.mCurrent    = suits.mRequested;
		suits.mChangeStep = 1;
	}
	if (LoadPlayerSuitItem(player)) {
		suits.mChangeStep = 0;
		ApplyPlayerSuit(player);
		return TRUE;
	}
	return FALSE;
}

// loads the suit the change asked for, one call a frame: TRUE once its object is placed and
// reading the player's animations. The GameCube's LoadPlayerSuitItem; its second step (the
// suit's own animation file) is gone -- the suit sources the player's NW_Obj instead
BOOL LoadPlayerSuitItem(XObjChr* player)
{
	if (player->mSuits.mCurrent == 0) {
		player->mSuits.mLoadStep = 0;
	}
	if (player->mSuits.mLoadStep == 0) {
		return TRUE;
	}
	switch (player->mSuits.mLoadStep) {
	case 1: {
		XObjDress* suit = &player->mSuits.mObjects[player->mSuits.mCurrent];
		s32 id          = player->mSuits.mCurrent == 7 ? gSpecialSuitSpawnIds[player->mSuits.mSpecial] : player->mSuits.mCurrent + 25;
		if (suit->LoadFromPlacement(CoordInfo(GetSpawnData(id)))) {
			suit->SetAnmSource(&player->mObject);
			player->mSuits.mLoadStep = 0;
			return TRUE;
		}
		break;
	}
	case 2:
		player->mSuits.mLoadStep = 0;
		return TRUE;
	}
	return FALSE;
}

// mounts the attachment objects on the player's joints once the new suit's model is there,
// then restarts the idle animation. The GameCube's ApplyPlayerSuit; the Wii version finds
// the mount joints by name on the nw4r model instead of grafting HSD joint trees
void ApplyPlayerSuit(XObjChr* player)
{
	if ((player->mStatus.mFlags & 1) && player->mSuits.mObjects[player->mSuits.mCurrent].mObject.m_pScnMdl != NULL) {
		player->ClearAnim();
		if (player->GetAttachment() == 2) {
			player->vf290(FALSE);
		}
		player->mCopterObj.SetParent(player->GetWorldMtx("head"), FALSE);
		player->mPopperObj.SetParent(player->GetWorldMtx("l_arm_chn"), FALSE);
		player->mRadarObj.SetParent(player->GetWorldMtx("head"), FALSE);
		player->mOXObj.SetParent(player->GetWorldMtx("head"), FALSE);
		if (!gGame.GetStatusFlags(0x100)) {
			player->vf28C(FALSE);
		}
		if (player->GetAttachment() == 2) {
			player->vf290(TRUE);
		}
	}
	if (player->GetAttachment() == 1 || player->GetAttachment() == 3) {
		player->SetAnim(0x4A, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	} else {
		player->SetAnim(17, FALSE, 0.0f, 1.0f, 1.0f, 15.0f);
		player->mIdleLoops = 3;
	}
}

// NONMATCHING: same instruction multiset, call set and control flow; retail keeps this in r31,
// the string base in r30 and a call result in r29, ours in r30, r29 and r31, as in
// UpdatePlayerSuitChange. The string loads differ only through the string pool (top of the file)

// _40, the GameCube's XObjChr::Release with RemovePlayerSuit folded in: the player flags and
// the pad reset, the base matrix, the carried object's saved state, both animation archives,
// the four attachments back on his own joints, the worn suit and the event script
void XObjChr::Release()
{
	mPad.mReset          = TRUE;
	mPlayerStatus.mFlags = 0;
	mPlayerStatus.mFlags |= 0x20000000;
	mPlayerStatus.mFlags |= 7;
	if (HasModel()) {
		ClearBaseMtx();
	}
	if (mLift.mState != 0) {
		XObj* target = mLift.mTarget;
		if (target != NULL) {
			if ((s16)target->GetPool() == 8) {
				mSavedTarget      = target->GetObjFlags();
				mSavedTargetAnim  = mLift.mTarget->GetAnimId();
				mSavedTargetState = mLift.mTargetState;
			}
		}
	} else {
		switch (GetAttachment()) {
		case 4:
		case 5:
		case 6:
		case 7:
			mAttachment = 0;
			break;
		}
	}
	fn_800AF12C(this);
	if (mAttachmentAnim.mAnm.mFile.IsLoaded()) {
		mAttachmentAnim.mAnm.Release(TRUE);
		mAttachmentAnim.mAnm.mFile.Close();
	}
	if (mSuitAnim.mAnm.mFile.IsLoaded()) {
		mSuitAnim.mAnm.Release(TRUE);
		mSuitAnim.mAnm.mFile.Close();
	}
	s32 anim  = GetAnimId();
	f32 frame = GetAnimFrame();
	ClearAnim();
	mCopterObj.SetParent(GetWorldMtx("head"), FALSE);
	mPopperObj.SetParent(GetWorldMtx("l_arm_chn"), FALSE);
	mRadarObj.SetParent(GetWorldMtx("head"), FALSE);
	mOXObj.SetParent(GetWorldMtx("head"), FALSE);
	if (mSuits.mObjects[mSuits.mCurrent].mStatus.mFlags & 1ULL) {
		if (GetAttachment() == 2) {
			mSuits.mObjects[mSuits.mCurrent].vf290(FALSE);
		}
		mSuits.mObjects[mSuits.mCurrent].ClearAnim();
		mSuits.mObjects[mSuits.mCurrent].Release();
	}
	if (mSuitAnim.mAnm.mFile.IsLoaded()) {
		mSuitAnim.mAnm.Release(TRUE);
		mSuitAnim.mAnm.mFile.Close();
	}
	SetAnim(anim, TRUE, frame, 1.0f, 1.0f, 15.0f);
	if (mEvt.mData.mScript != NULL) {
		ResetEventScriptState(&mEvt, FALSE, FALSE, FALSE, FALSE);
	}
}

// reads the player's pad once more
void fn_800CE48C(XObjChr* player)
{
	player->mPad.Update(gWiiGameCubePads, 0);
}

// picks up again what he was holding before the reset, TRUE once it is back in his hands;
// the GameCube's RestorePlayerHeldItem. The Wii flags the respawned object as carried
// (0x10000, what ResetPlayerAttachment clears) and, while he holds a tool, mirrors his
// own hidden flag into the target's 0x20000000
extern "C" BOOL RestorePlayerHeldItem(XObjChr* chr)
{
	if (chr->mLift.mState != 0) {
		XObj* target = chr->mLift.mTarget;
		if (target != NULL) {
			if ((s16)target->GetPool() == 24) {
				chr->mLift.mTarget      = &chr->mPlug;
				chr->mLift.mTargetFloor = chr->mLift.mTarget->mSelectedFloorIndex;
				chr->mPlug.mStatus.mFlags |= 0x0400000000000000ULL;
				chr->SetAnim(8, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
				return TRUE;
			}
		}
		ResetPlayerLiftAction(&chr->mLift);
	}

	s16 id = chr->mSavedTarget;
	if (id >= 0) {
		chr->mPendingTarget = SpawnObjectFromPlacement(&gGame.mXObjs, &CoordInfo(GetStageObjectPlacementByIndex(id)), 0, TRUE);
		chr->mSavedTarget   = -1;
	}
	if (chr->mPendingTarget != NULL) {
		if (!(chr->mPendingTarget->mStatus.mFlags & 0x0040000000000000ULL)) {
			chr->mPendingTarget->mStatus.mFlags |= 0x10000;
			ResetPlayerLiftAction(&chr->mLift);
			chr->mLift.mState = 4;
			chr->mLift.SetTarget(chr->mPendingTarget);
			chr->mLift.mTargetState = 4;
			chr->mLift.mTarget->SetAnim(chr->mSavedTargetAnim, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			chr->mLift.mTarget->mStatus.mFlags |= 0x0400000000000000ULL;
			chr->SetAnim(8, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
			chr->mPendingTarget = NULL;
			if (IsCarryingSquirter(&chr->mLift)) {
				ApplyPlayerItemTintToTarget(&chr->mLift);
			}
			if (IsCarryingToothbrush(&chr->mLift) || IsCarryingSpoon(&chr->mLift) || IsCarryingMug(&chr->mLift)
			    || IsCarryingSquirter(&chr->mLift)) {
				if ((chr->mStatus.mFlags & 0x20000000) != 0) {
					if ((chr->mLift.mTarget->mStatus.mFlags & 0x20000000) == 0) {
						chr->mLift.mTarget->mStatus.mFlags |= 0x20000000;
					}
				} else if ((chr->mLift.mTarget->mStatus.mFlags & 0x20000000) != 0) {
					chr->mLift.mTarget->mStatus.mFlags &= ~0x20000000ULL;
				}
			}
			return TRUE;
		}
	} else {
		return TRUE;
	}
	return FALSE;
}

void SetPlayerActionTarget(XAction* action, XObj* target)
{
	action->mTarget      = target;
	action->mTargetFloor = action->mTarget->mSelectedFloorIndex;
}

s32 GetSelectedFloorIndex(const XObj* object)
{
	return object->mSelectedFloorIndex;
}

PlayerTurnState gPlayerTurnState;

// NONMATCHING: the one-time pose calibration (the hang offset is read at anim 0x13's end frame), regular frame, turning, auto-approach,
// attachments, events and effects are present; retail open-codes the result-0 ClosePlayerEquipmentRings
// sequence here; aggregate/register allocation still differs. Named, explicit-copy and
// two SetTargetOffset forms did not reproduce the three calibrated action offsets' CVec conversion/copy homes.
void XObjChr::UpdateObject(u32 frames)
{
	static bool sPoseInitPending = true; // the name is ours

	CPadOne* pad = &mPad;
	if (sPoseInitPending) {
		sPoseInitPending = false;
		s32 savedAnim    = GetAnimId();
		Vec savedRot     = mMoveRotate;
		SetRotationY(0.0f);
		SetAnim(8, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
		gGame.mGs.mScene.mHead->PushBack(mObject.m_pScnMdl);
		fn_802AEDA0(&gGame.mGs.mScene, 0);
		gGame.mGs.mScene.mHead->Clear();
		mLift.mTargetOffset.Set(fn_800E5A48(this));
		SetAnim(0x13, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
		SetAnim(0x13, TRUE, GetAnimEndFrame(), 1.0f, 1.0f, 15.0f);
		UpdateAnim(0.0f);
		mHang.mTargetOffset.Set(GetWorldPos("second_null") - *GetPos());
		SetAnim(0x8A, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
		UpdateAnim(0.0f);
		mRope.mTargetOffset.Set(GetWorldPos("second_null") - *GetPos());
		SetAnim(0x36, TRUE, 0.0f, 1.0f, 1.0f, 15.0f);
		UpdateAnim(0.0f);
		mTumble.mFade.mActive = FALSE;
		mTumble.mFade.mOffset = GetWorldPos("neck") - *GetPos();
		mTumble.mFade.mAmount = 0.0f;
		SetAnim(savedAnim, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		SetRotationY(savedRot.y);
	}
	if (mPad.mReset && !mMenu.IsOpen() && !mOXMenu.mStarted && !gGame.mMenu.mActive && !mSuits.mChangeStep)
		*pad = gWiiPads[0];
	else
		pad->Clear();
	if (mMenu.IsOpening() && mTumble.mState) {
		PlayWiiSoundEffect(&gGame.mSound, 0xF3, 1.0f, 0.0f);
		if (mMenu.mAtc.mMenuType != 3) {
			mMenu.mSel = mMenu.mPrevSel;
		}
		mMenu.mAtc.Select(0);
		mMenu.mDrs.Select(0);
	}
	mStick[1] = mStick[0];
	mStick[3] = mStick[2];
	mStick[0] = gGame.IsRunning() && !gGame.mEvt.mData.mScript ? GetControlStickMagnitude(pad) : 0.0f;
	mStick[2] = mStick[0] > 0 ? -(f32)atan2(pad->mStick.x, pad->mStick.y) : -1.f;
	if (gGame.IsRunning() && !gGame.GetStatusFlags(0x400) && !gGame.GetStatusFlags(0x800)
	    && (!gGame.mEvt.mData.mScript || (gGame.mStage == 0x16 && (mPlayerStatus.mFlags & 0x80000000)))
	    && (mLift.mState == 0 || mLift.mState == 4) && mHang.mState == 0 && mJump.mState == 0 && mLadder.mState == 0 && mRope.mState == 0
	    && mPush.mState == 0 && mTumble.mState == 0 && mCopter.mState == 0 && mPopper.mState == 0 && mRadar.mState == 0
	    && GetAnimId() != 0x79 && GetAnimId() != 0x89 && GetAnimId() != 0xE0) {
		f32 remote  = nw4r::math::FAbs(gWiiPointer.mRemoteAcceleration[0].y - gWiiPointer.mRemoteAcceleration[1].y);
		f32 nunchuk = nw4r::math::FAbs(gWiiPointer.mNunchukAcceleration[0].y - gWiiPointer.mNunchukAcceleration[1].y);
		if (remote > 2.0f || nunchuk > 2.0f) {
			_1C9B8[0] = 0.5f * gRefreshRate;
		} else {
			_1C9B8[0] -= frames;
			if (_1C9B8[0] <= 0.0f) {
				_1C9B8[0] = 0.0f;
				_1C9B8[1] = 0.0f;
			}
		}
		if (_1C9B8[0] > 0.0f) {
			if (remote > 2.0f)
				_1C9B8[1] += frames;
			if (nunchuk > 2.0f)
				_1C9B8[1] += frames;
		}
		if (_1C9B8[1] < 0.2f * gRefreshRate) {
			_1C9B8[2] -= 0.1f * frames;
			if (_1C9B8[2] < 0.0f)
				_1C9B8[2] = 0.0f;
		} else {
			_1C9B8[2] += 0.07f * frames;
			if (_1C9B8[2] > 1.0f)
				_1C9B8[2] = 1.0f;
		}
		if (_1C9B8[2] > 0.0f) {
			_1C9C4[0] = fmod(0.125f * _1C9B8[2] + _1C9C4[0], 1.0);
			mStick[0] = 0.95f * _1C9B8[2];
			mStick[2] = 2.0f * (PI * _1C9C4[0]);
		} else {
			f32 angle = WrapAngle(mMoveRotate.y - gGame.mMotionControlCamera.mCamera.mView.mAngle.y);
			_1C9C4[0] = angle / TWO_PI;
		}
		if (_1C9B8[2] >= 1.0f) {
			if ((_1C9C4[1] += frames) > 3 * gRefreshRate) {
				_1C9C4[1] = 3 * gRefreshRate;
				if (mPlayerStatus.mFlags & 0x20000000)
					mTumble.mState = 10;
			}
			if (!IsWiiSfxPlaying(&gGame.mSound, 0x76))
				PlayWiiSoundEffect(&gGame.mSound, 0x76, 1.0f, 0.0f);
		} else {
			_1C9C4[1] = 0.0f;
		}
	} else {
		_1C9B8[0] = 0.0f;
		_1C9B8[1] = 0.0f;
		_1C9B8[2] = 0.0f;
		_1C9C4[0] = 0.0f;
		_1C9C4[1] = 0.0f;
		if (gGame.mStage == 0x16 && (mPlayerStatus.mFlags & 0x80000000)) {
			fn_800FCD1C(&mLift);
			fn_800FCDF0(&mLift);
			fn_800FCE60(&mLift);
			if (mPopper.mState)
				ResetPlayerPopperAction(&mPopper);
			if (mRadar.mState)
				fn_8010C0F4(&mRadar);
			if (mTumble.mState)
				FinishTumbleAction(&mTumble);
		}
	}
	if (gGame.IsRunning() && !gGame.mEvt.mData.mScript && GetAttachment() != 1 && GetAttachment() != 2 && GetAttachment() != 3
	    && (mLift.mState == 0
	        || (mLift.mState == 4 && !IsCarryingToothbrush(&mLift) && !IsCarryingSpoon(&mLift) && !IsCarryingMug(&mLift)
	            && !IsCarryingSquirter(&mLift)))
	    && !mHang.mState && !mJump.mState && !mLadder.mState && !mRope.mState && !mPush.mState && !mTumble.mState && !mCopter.mState
	    && !mPopper.mState && !mRadar.mState) {
		if (mPreviousContactObject < 0 && !_0A70 && (pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x100))
		    && (mHitObjectIndex < 0 || mHitObjectIndex == mFloorContactObjects[0]
		        || (!IsLiftTargetPlug(&mLift) && mHitObjectIndex >= 0
		            && (GetGameObjectByIndex(&gGame, mHitObjectIndex)->mStatus.mFlags & 0x20)))) {
			mNearDistance = 2;
			do {
				if ((mPreviousContactObject = FindNearbyPlayerInteraction(this, mNearDistance)) >= 0) {
					XObj* object = GetGameObjectByIndex(&gGame, mPreviousContactObject);
					mContactPos.Set(*object->GetPos());
					mLastContactFloorIndex = object->mSelectedFloorIndex;
					Vec edge               = object->mMoveTranslate + object->mEdges[object->mSelectedFloorIndex].mContactOffset;
					mEdgePos               = edge;
					break;
				}
			} while ((mNearDistance += 1.0f) <= 10);
			if (mPreviousContactObject >= 0) {
				mAutoActionStart  = mMoveTranslate;
				mAutoActionFrames = 0;
			}
		}
		if (mPreviousContactObject >= 0) {
			mStick[2] = WrapAngle((f32)atan2(mEdgePos.x - mMoveTranslate.x, mEdgePos.z - mMoveTranslate.z))
			          - gGame.mMotionControlCamera.mCamera.mView.mAngle.y;
			mStick[0] = 0.8f;
		}
	} else {
		mPreviousContactObject = -1;
		mNearDistance          = 2;
	}
	mLiftPlugFlags &= ~0x80;

	f32 direction;
	f32 speed = 1.2f * mStick[0];

	s32 hangState = mHang.mState;
	if (!hangState && !mJump.mState && !mLadder.mState && !mRope.mState && !mPush.mState && !mTumble.mState && !mCopter.mState
	    && (mPopper.mState == 0 || mPopper.mState == 8 || mPopper.mState == 4) && !mRadar.mState)
		speed *= 1.2f;
	if (speed > 0 && speed < 0.5f)
		speed = 0.5f;
	if (speed > 1.0f)
		speed *= speed;

	// the angle wraps are written out here: retail wraps direction (and the push yaw) in its own register, where the
	// WrapAngle inline leaves a copy (fmr) behind each one
	if (speed > 0) {

		if (gGame.GetStatusFlags(0x100)) {
			if (gGame.GetStatusFlags(0x200)) {
				if ((mStick[2] >= 0 && mStick[2] <= HALF_PI) || (mStick[2] <= 0 && mStick[2] >= -HALF_PI)) {
					direction = mMoveTarget1.y + (2 * DEG2RAD * frames) * (mStick[2] / HALF_PI);
					while (direction < 0.0f)
						direction += TWO_PI;
					while (direction >= TWO_PI)
						direction -= TWO_PI;
				} else if (mStick[2] >= HALF_PI && mStick[2] <= 130 * DEG2RAD) {
					direction = mMoveTarget1.y + (2 * DEG2RAD * frames) * ((130 * DEG2RAD - mStick[2]) / (40 * DEG2RAD));
					while (direction < 0.0f)
						direction += TWO_PI;
					while (direction >= TWO_PI)
						direction -= TWO_PI;
				} else if (mStick[2] <= -HALF_PI && mStick[2] >= -130 * DEG2RAD) {
					direction = mMoveTarget1.y + (2 * DEG2RAD * frames) * ((-130 * DEG2RAD - mStick[2]) / HALF_PI);
					while (direction < 0.0f)
						direction += TWO_PI;
					while (direction >= TWO_PI)
						direction -= TWO_PI;
				} else
					direction = -WrapAngle(mStick[2] + mMoveTarget1.y);
			} else {
				direction = NAN;
				speed     = 0;
			}
		} else if (hangState == 5) {
			f32 yaw   = mMoveRotate.y;
			f32 angle = WrapAngle((mStick[2] + gGame.mMotionControlCamera.mCamera.mView.mAngle.y) - yaw);
			if (angle >= 30 * DEG2RAD && angle < 150 * DEG2RAD) {
				direction            = TWO_PI + WrapAngle(HALF_PI + yaw);
				mHang.mMoveDirection = -1;
				speed                = 0.5f;
			} else if (angle >= 210 * DEG2RAD && angle < 330 * DEG2RAD) {
				direction            = TWO_PI + WrapAngle(yaw - HALF_PI);
				mHang.mMoveDirection = 1;
				speed                = 0.5f;
			} else {
				direction            = NAN;
				speed                = 0;
				mHang.mMoveDirection = 0;
			}
		} else if (mCopter.mState == 3) {
			mCopter.mMoveDirection = 1;
			direction              = mStick[2] + gGame.mMotionControlCamera.mCamera.mView.mAngle.y;
			while (direction < 0.0f)
				direction += TWO_PI;
			while (direction >= TWO_PI)
				direction -= TWO_PI;
		} else if (mCopter.mState == 4 || mCopter.mState == 7 || mCopter.mState == 8) {
			if ((gGame.GetStatusFlags(0x40000000)) && IsStopped(this)) {
				direction = NAN;
				speed     = 0;
			} else {
				mCopter.mMoveDirection = 1;
				direction              = mStick[2] + gGame.mMotionControlCamera.mCamera.mView.mAngle.y;
				while (direction < 0.0f)
					direction += TWO_PI;
				while (direction >= TWO_PI)
					direction -= TWO_PI;
				speed *= 0.75f;
			}
		} else if (mPopper.mState == 3 || mPopper.mState == 4) {
			direction = mStick[2] + gGame.mMotionControlCamera.mCamera.mView.mAngle.y;
			while (direction < 0.0f)
				direction += TWO_PI;
			while (direction >= TWO_PI)
				direction -= TWO_PI;
		} else if (mPopper.mState == 8) {
			// he stands still while the popper's shot (anim 5) leaves
			if (mPopperObj.GetAnimId() == 5 && mPopperObj.GetAnimFrame() <= 15.0f) {
				direction = NAN;
				speed     = 0;
			} else {
				direction = mStick[2] + gGame.mMotionControlCamera.mCamera.mView.mAngle.y;
				while (direction < 0.0f)
					direction += TWO_PI;
				while (direction >= TWO_PI)
					direction -= TWO_PI;
			}
		} else if (mRope.mState == 5) {
			if (pad->mStick.y > 0.1f) {
				mRope.mMoveDirection = 1;
				f32 anim             = GetAnimId();
				if (anim == 139.0f || anim == 138.0f)
					speed = 0.32f;
				else if (anim == 141.0f || anim == 140.0f)
					speed = 0.12f;
				else
					speed = 0;
			} else if (pad->mStick.y < -0.1f) {
				mRope.mMoveDirection = -1;
				speed                = 0.4f;
			} else {
				mRope.mMoveDirection = 0;
			}
			direction = NAN;
		} else if (mLadder.mState == 5) {
			if (pad->mStick.y > 0.1f) {
				mLadder.mMoveDirection = 1;
				speed                  = 0;
			} else if (pad->mStick.y < -0.1f) {
				mLadder.mMoveDirection = -1;
				speed                  = 0;
			} else {
				mLadder.mMoveDirection = 0;
			}
			direction = NAN;
		} else if (mPush.mState == 2) {
			f32 yaw      = mMoveRotate.y;
			f32 relative = WrapAngle(HALF_PI + ((mStick[2] + gGame.mMotionControlCamera.mCamera.mView.mAngle.y) - yaw));
			if (relative >= 0 && relative < PI) {
				mPush.mMoveDirection = 1;
			} else {
				mPush.mMoveDirection = -1;
				yaw                  = PI + yaw;
			}
			while (yaw < 0.0f)
				yaw += TWO_PI;
			while (yaw >= TWO_PI)
				yaw -= TWO_PI;
			direction = TWO_PI + yaw;
			if (!mPush.mTarget || mPush.mPushPositionClamped)
				speed = 0;
			else
				speed = 1.5f;
		} else {
			direction = mStick[2] + gGame.mMotionControlCamera.mCamera.mView.mAngle.y;
			while (direction < 0.0f)
				direction += TWO_PI;
			while (direction >= TWO_PI)
				direction -= TWO_PI;
		}
		if (__fpclassifyf(mHeldMoveAngle) != FP_NAN)
			direction = mHeldMoveAngle + (mStick[2] - mHeldStickAngle);
		mMoveAngle = direction;
	} else {
		direction = NAN;
		if (hangState == 5 && mHang.mMoveDirection)
			mHang.mMoveDirection = 0;
		else if (mCopter.mState == 3 && mCopter.mMoveDirection)
			mCopter.mMoveDirection = 0;
		else if (mRope.mState == 5) {
			if (GetAnimId() == 139) {
				speed                = 0.32f;
				mRope.mMoveDirection = 2;
			} else if (GetAnimId() == 141) {
				speed                = 0.12f;
				mRope.mMoveDirection = 2;
			} else if (mRope.mMoveDirection != 0) {
				mRope.mMoveDirection = 0;
			}
		} else if (mLadder.mState == 5 && mLadder.mMoveDirection)
			mLadder.mMoveDirection = 0;
		else if (mPush.mState == 2 && mPush.mMoveDirection)
			mPush.mMoveDirection = 0;
		mHeldMoveAngle = mMoveAngle = NAN;
	}
	if (__fpclassifyf(mHeldMoveAngle) == FP_NAN)
		mHeldStickAngle = mStick[2];
	else if (nw4r::math::FAbs(mStick[2] - mHeldStickAngle) >= 3 * DEG2RAD) {
		mHeldMoveAngle = mMoveAngle = NAN;
		mHeldStickAngle             = mStick[2];
	}
	if (__fpclassifyf(mWalkHeading) != FP_NAN)
		direction = mWalkHeading;
	f32 scale = UpdatePlayerActions(this, frames);
	if (scale == 0.0f) {
		speed     = 0.0f;
		direction = NAN;
	} else {
		speed *= scale;
	}
	UpdatePlayerSuitChange(this);
	UpdatePlayerMovementAndContacts(this, frames, speed, direction);
	UpdatePlayerActionAnimations(this, frames);
	XObj::UpdateObject(frames);
	mCopterObj.UpdateObject(frames);
	mPopperObj.UpdateObject(frames);
	mRadarObj.UpdateObject(frames);
	mOXObj.UpdateObject(frames);
	if ((mSuits.mObjects[mSuits.mCurrent].mStatus.mFlags & 1ULL) && mSuits.mChangeStep != 3) {
		XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
		suit->SetPos(*GetPos());
		suit->SetRot(mMoveRotate);
		suit->SetScale(*GetScale());
		suit->UpdateObject(frames);
	}
	if (IsCarryingToothbrush(&mLift) || IsCarryingSpoon(&mLift) || IsCarryingSquirter(&mLift)) {
		const Vec& rgb1 = mAnmQueue.mColorStep[0].mValue;
		u32 color1      = ((u32)rgb1.x << 24) | ((u32)rgb1.y << 16) | ((u32)rgb1.z << 8);
		mLift.mTarget->mColor1.Set((color1 >> 24) & 0xFF, (color1 >> 16) & 0xFF, (color1 >> 8) & 0xFF, (s32)(color1 & 0xFF));
		mLift.mTarget->mColorsChanged = TRUE;
		const Vec& rgb0               = mAnmQueue.mColorStep[1].mValue;
		u32 color0                    = ((u32)rgb0.x << 24) | ((u32)rgb0.y << 16) | ((u32)rgb0.z << 8);
		mLift.mTarget->mColor0.Set((color0 >> 24) & 0xFF, (color0 >> 16) & 0xFF, (color0 >> 8) & 0xFF, (s32)(color0 & 0xFF));
		mLift.mTarget->mColorsChanged = TRUE;
	}
	if (__fpclassifyf(mWalkHeading) != FP_NAN) {
		CVec& target = mMoveTarget0;
		if (*GetPos() == target) {
			mMoveSpeed0.Set(0.0f, 0.0f, 0.0f);
			mWalkHeading = NAN;
		} else if (PSVECDistance(GetPos(), &target) <= 0.000001f) {
			SetPos(target);
			mMoveSpeed0.Set(0.0f, 0.0f, 0.0f);
			mWalkHeading = NAN;
		}
	}
	if (mJump.mState == 2 || mJump.mState == 3 || mHang.mState == 10 || mRope.mState == 9 || mLadder.mState == 10 || mCopter.mState == 5)
		mFallDistance += mLastPos.y - mMoveTranslate.y;
	else
		mFallDistance = 0.0f;
	UpdatePlayerBattery(this, frames);
	mGroundType                  = GetPlayerGroundType(this);
	mFrameTime.mLastFrame        = mFrameTime.mFrame;
	mFrameTime.mFrame            = GetAnimFrame();
	PlayerFrameParticle particle = ProcessPlayerFrameEvents(this, &mFrameTime, gPlayerAnimationFrameEvents);
	if (particle.mCode >= 0 && !gGame.GetStatusFlags(0x100)) {
		EffectInstance* effect = fn_800A11A4(gGame.mEvtPtcl.mEffects, particle.mCode | 0x10000, 1);
		if (effect != NULL) {
			effect->pos   = particle.mTranslate;
			effect->rot   = particle.mRotate;
			effect->scale = particle.mScale;
			UpdateEffectMtx(effect);
		}
	}
	if (mCopterObj.mVisible) {
		ProcessPlayerFrameEvents(&mCopterObj, NULL, gCopterAnimationFrameEvents);
	}
	CVec neck     = GetJointWorldPos("neck");
	mLook.mOffset = (Vec) { 0.0f, neck.y - GetPos()->y + 3.0f * mMoveScale.y, 0.0f };
	if (mLook.mActive != 0) {
		if (mLook.mFade < 1.0f) {
			mLook.mFade += 1.0f / (0.3f * gRefreshRate) * frames;
			if (mLook.mFade >= 1.0f)
				mLook.mFade = 1.0f;
			mLook.mPulse = mLook.mFade;
		}
	} else if (mLook.mFade > 0.0f) {
		mLook.mFade -= 1.0f / (0.3f * gRefreshRate) * frames;
		if (mLook.mFade <= 0.0f)
			mLook.mFade = 0.0f;
	}
	if (mLook.mFade > 0.0f) {
		mLook.mPhase = fmod(mLook.mPhase + frames * 6, 360.0);
		if (mLook.mFade >= 1.0f) {
			mLook.mPulse += 1.0f / (0.3f * gRefreshRate) * frames;
			if (mLook.mPulse >= 2.0f)
				mLook.mPulse = fmod(mLook.mPulse, 2.0);
		}
	}
	UpdateParticlePool(&mDust.mPtcl, frames);
	UpdateTumbleFade(&mTumble.mFade, mTumble.mState == 2 || mTumble.mState == 16, frames);
	UpdateRadarBeamAnimation(&mRadar, frames);
	for (s32 i = 0; i < 10; ++i) {
		if (gPointParticleSlots[i]) {
			UpdatePointParticleDisplay(gPointParticleSlots[i], frames);
			if (gPointParticleSlots[i]->IsFree())
				gPointParticleSlots[i] = NULL;
		}
	}
	UpdateSpiralTrail(&lbl_8045BBD0, frames);
	if (mPad.mReset && !(_1C9B8[2] > 0.0f)) {
		gPlayerTurnState.previousHeading = gPlayerTurnState.heading;
		gPlayerTurnState.heading         = WrapAngle(mMoveRotate.y);
		gPlayerTurnState.previousChange  = gPlayerTurnState.change;
		gPlayerTurnState.change          = gPlayerTurnState.heading - gPlayerTurnState.previousHeading;
		if (gPlayerTurnState.change > PI)
			gPlayerTurnState.change -= TWO_PI;
		else if (gPlayerTurnState.change < -PI)
			gPlayerTurnState.change += TWO_PI;
		gPlayerTurnState.total += gPlayerTurnState.change;
		if (gPlayerTurnState.change * gPlayerTurnState.previousChange <= 0.0f)
			gPlayerTurnState.total = 0.0f;
		else if (nw4r::math::FAbs(gPlayerTurnState.change) < 10.0f * DEG2RAD)
			gPlayerTurnState.total = 0.0f;
		if (nw4r::math::FAbs((f32)(s32)(gPlayerTurnState.total / TWO_PI)) >= 5.0f) {
			mTumble.mState         = 10;
			gPlayerTurnState.total = 0.0f;
		}
	}
	mEyeAim.Step(frames);
	if (mCameraTargetMargin < mCameraTargetMarginSetting) {
		if ((mCameraTargetMargin += 0.01f * frames) > mCameraTargetMarginSetting)
			mCameraTargetMargin = mCameraTargetMarginSetting;
	} else if (mCameraTargetMargin > mCameraTargetMarginSetting) {
		if ((mCameraTargetMargin -= 0.01f * frames) < mCameraTargetMarginSetting)
			mCameraTargetMargin = mCameraTargetMarginSetting;
	}
	UpdatePlayerHeadOffset(this, frames);
	const Vec* pos       = GetPos();
	CSound3DActor* actor = mActor[0].mActor;
	if (actor != NULL && actor->mHandle.IsAttachedSound()) {
		actor->SetPosition(nw4r::math::VEC3(*pos));
		actor->UpdateFade(frames);
	}
}

TVec* GetObjectMoveRotation(CObj* object)
{
	return &object->mMoveRotate;
}

void SetObjectYAndTarget(CObjVec* value, f32 y)
{
	value->mValue.y  = y;
	value->mTarget.y = y;
}

void CopyVecToCVec(Vec* dst, const Vec* src)
{
	dst->x = src->x;
	dst->y = src->y;
	dst->z = src->z;
}

BOOL IsPlayerRingMenuOpen(const XObjChrMenu* menu)
{
	return menu->IsOpen();
}

s32 IsGameMenuActive(const CGame* game)
{
	return game->mMenu.mActive;
}

BOOL IsTumbleActionState(const XAction* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

BOOL IsEventScriptActive(const CGame* game)
{
	return game->mEvt.mData.mScript != NULL;
}

// how far the control stick is pushed
f32 GetControlStickMagnitude(const CPadOne* pad)
{
	f32 x = pad->mStick.x;
	f32 y = pad->mStick.y;
	return nw4r::math::FSqrt(x * x + y * y);
}

// 0 the stage he is on, 1 the one before
s32 fn_800D168C(const CGame* game, s32 index)
{
	return (&game->mStage)[index];
}

u32 GetMaskedPlayerStatus(const XObjChr* chr, u32 mask)
{
	return mask & chr->mPlayerStatus.mFlags;
}

u32 GetMaskedPlayerStatusFlags(const XObjChr* chr, u32 mask)
{
	return mask & chr->mPlayerStatus.mFlags;
}

BOOL IsHangActionState(const XAction* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

BOOL IsPopperActionState(const XAction* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

BOOL IsRadarActionState(const XAction* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

BOOL fn_800D1748(const XObjChr* chr)
{
	return chr->_1C9B8[2] > 0.0f;
}

f32 fn_800D1764(const XObjChr* chr, s32 index)
{
	return chr->_1C9B8[index];
}

f32 WrapPlayerActionAngle(f32 angle)
{
	angle = WrapAngle(angle);
	return angle;
}

f32 GetVectorDistance(const Vec* a, const Vec* b)
{
	return PSVECDistance((Vec*)a, (Vec*)b);
}

void XObjChr::UpdateAnim(f32 speed)
{
	CObj::UpdateAnim(speed);
	if (speed == 0.0f) {
		m_pRoot->PushBack(mObject.m_pScnMdl);
		if (mSuits.mObjects[mSuits.mCurrent].mStatus.mFlags & 1ULL) {
			mSuits.mObjects[mSuits.mCurrent].SetPos(*GetPos());
			mSuits.mObjects[mSuits.mCurrent].SetRot(mMoveRotate);
			mSuits.mObjects[mSuits.mCurrent].SetScale(*GetScale());
			mSuits.mObjects[mSuits.mCurrent].UpdateAnim(speed);
			m_pRoot->PushBack(mSuits.mObjects[mSuits.mCurrent].mObject.m_pScnMdl);
			if (mSuits.mCurrent == 3 || mSuits.mCurrent == 6) {
				m_pRoot->PushBack(mSuits.mParts[mSuits.mCurrent].mObject.m_pScnMdl);
			}
		}
		if (IsLiftTargetPlug(&mLift)) {
			UpdateHeldObject(&mLift, 1);
			m_pRoot->PushBack(mPlug.mObject.m_pScnMdl);
		}
		m_pRoot->UpdateFrame();
		m_pRoot->CalcVtx();
		m_pRoot->CalcWorld();
		m_pRoot->Clear();
	}
}

// moves what he carries along and queues its model for the scene
void fn_800D1A8C(XObjChr* player, u32 frames)
{
	if (player->mLift.mTarget != NULL) {
		UpdateHeldObject(&player->mLift, frames);
		if (player->mLift.mTarget != NULL) {
			gGame.mGs.mScene.mHead->PushBack(player->mLift.mTarget->mObject.m_pScnMdl);
		}
	}
}

// the same for what he pushes
void fn_800D1AF8(XObjChr* player, u32 frames)
{
	if (player->mPush.mTarget != NULL) {
		UpdatePushedObject(&player->mPush, frames);
		if (player->mPush.mTarget != NULL) {
			gGame.mGs.mScene.mHead->PushBack(player->mPush.mTarget->mObject.m_pScnMdl);
		}
	}
}

// the plug and its cord wire, queued for the scene with it
void fn_800D1B64(XObjChr* player, u32 frames)
{
	player->mPlug.UpdateObject(frames);
	gGame.mGs.mScene.mHead->PushBack(player->mPlug.mObject.m_pScnMdl);
	gGame.mGs.mScene.mHead->PushBack(player->mPlug.mWire.mObject.m_pScnMdl);
}

// the extra model of suits 3 and 6 while he wears one, queued for the scene
void fn_800D1BF0(XObjChr* player, u32 frames)
{
	if (player->mSuits.mObjects[player->mSuits.mCurrent].mStatus.mFlags & 1ULL) {
		s32 suit = player->mSuits.mCurrent;
		if (suit == 3 || suit == 6) {
			player->mSuits.mParts[suit].UpdateObject(frames);
			gGame.mGs.mScene.mHead->PushBack(player->mSuits.mParts[player->mSuits.mCurrent].mObject.m_pScnMdl);
		}
	}
}

void UpdatePlayerHeadOffset(XObjChr* chr, u32 frames)
{
	if (chr->mHeadOffsetReady == 0 && gGame.mEvt.mData.mScript == NULL)
		chr->mHeadOffsetReady = 1;
	f32 current, target, rate;
	if (IsPushActionState(&chr->mPush, 1) || IsPushActionState(&chr->mPush, 2)) {
		if (chr->mPush.mMoveDirection == 1)
			target = 8.0f;
		else if (chr->mPush.mMoveDirection == -1)
			target = -5.0f;
		else
			target = 0.0f;
		rate = 0.4f;
	} else if (gGame.mEvt.mData.mScript != NULL && chr->mHeadOffsetReady != 0) {
		target = 0.0f;
		rate   = 0.2f;
	} else if (IsRopeState(chr, 1) || IsRopeState(chr, 2) || IsRopeState(chr, 3) || IsRopeState(chr, 4) || IsRopeState(chr, 5)
	           || IsRopeState(chr, 6) || IsRopeState(chr, 7) || IsRopeState(chr, 8)) {
		target = 0.0f;
		rate   = 0.2f;
	} else {
		target = 5.0f;
		rate   = 0.2f;
	}
	if (__fpclassifyf(target) != FP_NAN) {
		current = chr->mHeadOffset;
		if (current > target) {
			const f32 next   = current - rate * frames;
			chr->mHeadOffset = next;
			if (next < target)
				chr->mHeadOffset = target;
		} else if (current < target) {
			const f32 next   = current + rate * frames;
			chr->mHeadOffset = next;
			if (next > target)
				chr->mHeadOffset = target;
		}
	}
}

void SpawnPlayerPointParticles(XObjChr*, s32 type, s32 value)
{
	for (s32 i = 0; i < 10; ++i) {
		if (gPointParticlePool[i].IsFree()) {
			for (s32 j = 0; j < 10; ++j) {
				if (gPointParticleSlots[j] == NULL) {
					gPointParticleSlots[j] = &gPointParticlePool[i];
					StartPointParticles(gPointParticleSlots[j], type, value);
					return;
				}
			}
			return;
		}
	}
}

// opens the rings unless an attachment or a suit is still changing
static inline void OpenPlayerEquipmentRings(XObjChr* chr)
{
	if (chr->mAttachmentRequest != -1)
		return;
	if (chr->mSuits.mChangeStep != 0)
		return;
	if (!chr->mMenu.IsOpen()) {
		StopMoving(chr);
		OpenMenus(chr);
	} else if (chr->mMenu.IsClosing()) {
		OpenMenus(chr);
	}
}

// NONMATCHING: the mDrs.mOpen test is a branch here; retail materializes mOpen <= 0
// through cntlzw/rlwnm into the open flag (init TRUE). Also the rotation copy as in StopPlayerMotion.
void SelectPlayerEquipmentRing(XObjChr* chr, s32 selection)
{
	if (selection >= 0) {
		chr->mMenu.mPrevSel = chr->mMenu.mSel;
		chr->mMenu.mSel     = selection;
	}
	if (chr->mMenu.IsOpening()) {
		FocusEquipmentRing(&chr->mMenu);
	} else {
		OpenPlayerEquipmentRings(chr);
	}
}

// closes both rings, 0 cancels, above 0 confirms, below 0 backs out
// NONMATCHING: retail plays the sound in each branch of a 0 / above 0 / below 0 chain (0x800D2A84,
// 0x800D2AC0, 0x800D2AE4), as GameCube retail does
void ClosePlayerEquipmentMenu(XObjChr* chr, s32 result)
{
	PlayWiiSoundEffect(&gGame.mSound, result > 0 ? 0xF5 : 0xF3, 1.0f, 0.0f);
	if (result <= 0 && chr->mMenu.mAtc.mMenuType != 3)
		chr->mMenu.mSel = chr->mMenu.mPrevSel;
	chr->mMenu.mAtc.Select(result);
	chr->mMenu.mDrs.Select(result);
}

// NONMATCHING: the action state flow and Wii pad masks are present; the pointer-
// driven ring-selection branches, automatic approach timing and aggregate/register
// allocation still differ from retail
f32 UpdatePlayerActions(XObjChr* player, u32 frames)
{
	if (GetMaskedPlayerStatus(player, 0x80000000))
		return 0;
	f32 speed          = -1;
	const CPadOne* pad = &player->mPad;
	if (gGame.IsRunning() && !IsEventScriptActive(&gGame) && (player->mPlayerStatus.mFlags & 0x20000000)
	    && (IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4))
	    && (IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0) && player->mLadder.IsState(0) && player->mRope.IsState(0)
	        && IsPushActionState(&player->mPush, 0) && IsTumbleActionState(&player->mTumble, 0) && player->mCopter.IsState(0)
	        && IsPopperActionState(&player->mPopper, 0) && IsRadarActionState(&player->mRadar, 0))) {
		if (!gGame.mMenu.mActive) {
			if (gWiiPointer.Check(0x100) && (gGame.GetStatusFlags(0x800000000000ULL)) && player->mAttachmentRequest < 0) {
				if (!(gGame.GetStatusFlags(0x100)))
					OpenPlayerEquipmentRings(player);
				else
					PlayWiiSoundEffect(&gGame.mSound, 0xF2, 1.0f, 0.0f);
			} else if (!IsPlayerAttachmentEquipped(player, 0) && (pad->mTrigger & 0x0002000000000020ULL)
			           && !(pad->mButton & 0x0080000000000000ULL) && (!(gGame.GetStatusFlags(0x100)) && player->mAttachmentRequest < 0)) {
				if (player->mAttachment != 0) {
					player->mAttachmentRequest = 0;
					player->mAttachmentStep    = 0;
				}
				return 0;
			}
		}
		if (!(gGame.GetStatusFlags(0x400))
		    && (IsPlayerAttachmentEquipped(player, 0) || IsPlayerAttachmentEquipped(player, 1) || IsPlayerAttachmentEquipped(player, 2)
		        || IsPlayerAttachmentEquipped(player, 3) || IsPlayerAttachmentEquipped(player, 4) || IsPlayerAttachmentEquipped(player, 5)
		        || IsPlayerAttachmentEquipped(player, 6) || IsPlayerAttachmentEquipped(player, 7)
		        || IsPlayerAttachmentEquipped(player, 8))) {
			BOOL press = (pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x500)) && player->mAttachmentRequest < 0;
			s32 mode;
			if (IsPlayerAttachmentEquipped(player, 1) || IsPlayerAttachmentEquipped(player, 2) || IsPlayerAttachmentEquipped(player, 3)) {
				switch (player->mAttachmentActionType) {
				case 1:
					mode = 1;
					break;
				case 2:
					mode = 2;
					break;
				default:
					mode = 0;
				}
			} else if (IsPlayerAttachmentEquipped(player, 6))
				mode = 0;
			else if (IsPlayerAttachmentEquipped(player, 4) || IsPlayerAttachmentEquipped(player, 5) || IsPlayerAttachmentEquipped(player, 7)
			         || IsPlayerAttachmentEquipped(player, 8))
				switch (player->mToolActionType) {
				case 1:
					mode = 1;
					break;
				default:
					mode = 0;
				}
			else
				mode = 2;
			{
				// what A may do this frame: the equipment's mode (0 nothing, 1 put it away first, 2 act) and whether the hands are free
				struct {
					s32 mode;
					BOOL emptyHands;
				} use          = { 0, 0 };
				use.mode       = mode;
				use.emptyHands = IsPlayerAttachmentEquipped(player, 0);
				if (press && player->mLetickerIndex >= 0) {
					XObj* object = GetGameObjectByIndex(&gGame, player->mLetickerIndex);
					if (object->mStatus.mFlags & 0x10000000000ULL)
						TryStartObjectEvent(&gGame, object->GetEventScript(), object, -1, -1);
				} else if (press || (player->mPreviousContactObject >= 0 && player->mPreviousContactObject == player->mHitObjectIndex)
				           || player->mClimbType) {
					BOOL handled       = FALSE;
					player->mClimbType = 0;
					if (use.emptyHands && player->mFloorContactObjects[2] >= 0
					    && player->mFloorContactObjects[2] != player->mFloorContactObjects[0]) {
						XObj* object = GetGameObjectByIndex(&gGame, player->mFloorContactObjects[2]);
						if (IsObjectLiftable(object)) {
							if ((IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4))
							    && object->mMaxFloorHeight > 1.f + player->GetPos()->y) {
								if (IsLiftActionState(&player->mLift, 4) && IsLiftTargetPlug(&player->mLift))
									ReleasePlayerLiftTarget(player);
								player->mLift.mState = 1;
								SetPlayerActionTarget(&player->mLift, object);
								player->mLift.mTargetState = 0;
								handled                    = true;
							}
						} else if (object->mStatus.mFlags & 0x10000000000ULL) {
							TryStartObjectEvent(&gGame, object->GetEventScript(), object, -1, -1);
							handled = true;
						}
					} else if (use.emptyHands && player->mFloorContactObjects[2] >= 0
					           && player->mFloorContactObjects[2] == player->mFloorContactObjects[0]
					           && player->mHitObjectIndex == player->mFloorContactObjects[2]) {
						XObj* object = GetGameObjectByIndex(&gGame, player->mFloorContactObjects[2]);
						if ((object->mStatus.mFlags & 0x10000000000ULL) && !(object->mStatus.mFlags & 0x100000000000ULL)
						    && (s16)GetObjectCategory(object) != 8) {
							TryStartObjectEvent(&gGame, object->GetEventScript(), object, -1, -1);
							handled = true;
						}
					}
					if (!handled && (IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4))
					    && player->mHitObjectIndex >= 0) {
						XObj* object = GetGameObjectByIndex(&gGame, player->mHitObjectIndex);
						if (use.emptyHands && IsObjectLiftable(object) && player->mHitObjectIndex != player->mFloorContactObjects[0]
						    && object->mMaxFloorHeight > 1.f + player->GetPos()->y) {
							if (IsLiftActionState(&player->mLift, 4) && IsLiftTargetPlug(&player->mLift))
								ReleasePlayerLiftTarget(player);
							player->mLift.mState = 1;
							SetPlayerActionTarget(&player->mLift, GetGameObjectByIndex(&gGame, player->mHitObjectIndex));
							player->mLift.mTargetState = 0;
						} else if (use.emptyHands && IsObjectClimbableLedge(object)) {
							// NONMATCHING: retail keeps an empty test of the ledge height here (fneg, fcmpu with 0, then
							// >= 12 with both outcomes branching to the same place); this compiler drops the empty body
							// and with it the height. The Wii starts no hang or jump from it.
							f32 height = fn_800D1740(object->mSelectedFloorHeight - player->mMoveTranslate.y);
							if (height != 0) {
								if (height >= 12) { }
							}
						} else if (IsObjectLadder(object)) {
							s32 dir = 0;
							if (object->mSelectedFloorIndex == 0) {
								if (player->mHitObjectIndex == player->mFloorContactObjects[0]) {
									f32 angle = WrapPlayerActionAngle(player->mMoveRotate.y - object->mMoveRotate.y);
									if (angle <= PI * .5f || angle >= PI * 1.5f)
										dir = -1;
								} else if (object->mSelectedFloorHeight > player->mMaxFloorHeight
								           && IsPositionBehindObject(&player->mLadder, player->GetPos(), object))
									dir = 1;
							}
							if (dir != 0) {
								if (use.mode == 1) {
									player->mClimbType     = 0;
									player->mNextClimbType = 1;
									if (player->mAttachment != 0) {
										player->mAttachmentRequest = 0;
										player->mAttachmentStep    = 0;
									}
								} else if (use.mode == 2) {
									if (IsLiftActionState(&player->mLift, 4) && IsLiftTargetPlug(&player->mLift))
										ReleasePlayerLiftTarget(player);
									if (dir > 0)
										player->mLadder.mState = 1;
									else if (dir < 0)
										player->mLadder.mState = 2;
									SetPlayerActionTarget(&player->mLadder, object);
								}
								StopPlayerMotion(player);
							}
						} else if (IsObjectRope(object)) {
							s32 dir = 0;
							if (object->mSelectedFloorIndex == 0) {
								if (player->mHitObjectIndex == player->mFloorContactObjects[0]) {
									f32 angle = WrapPlayerActionAngle(player->mMoveRotate.y - object->mMoveRotate.y);
									if (angle <= PI * .5f || angle >= PI * 1.5f)
										dir = -1;
								} else if (object->mSelectedFloorHeight > player->mMaxFloorHeight)
									dir = 1;
							}
							if (dir != 0) {
								if (use.mode == 1) {
									player->mClimbType     = 0;
									player->mNextClimbType = 2;
									if (player->mAttachment != 0) {
										player->mAttachmentRequest = 0;
										player->mAttachmentStep    = 0;
									}
								} else if (use.mode == 2) {
									if (IsLiftActionState(&player->mLift, 4) && IsLiftTargetPlug(&player->mLift))
										ReleasePlayerLiftTarget(player);
									if (dir > 0)
										player->mRope.mState = 1;
									else if (dir < 0)
										player->mRope.mState = 2;
									SetPlayerActionTarget(&player->mRope, object);
								}
								StopPlayerMotion(player);
							}
						}
						if ((IsLiftActionState(&player->mLift, 0)
						     || (IsLiftActionState(&player->mLift, 4) && IsLiftTargetPlug(&player->mLift)))
						    && (IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0) && player->mLadder.IsState(0)
						        && player->mRope.IsState(0) && IsPushActionState(&player->mPush, 0)
						        && IsTumbleActionState(&player->mTumble, 0) && player->mCopter.IsState(0)
						        && IsPopperActionState(&player->mPopper, 0) && IsRadarActionState(&player->mRadar, 0))
						    && IsObjectPushable(object) && player->mHitObjectIndex != player->mFloorContactObjects[0]) {
							if (IsLiftActionState(&player->mLift, 4) && IsLiftTargetPlug(&player->mLift))
								ReleasePlayerLiftTarget(player);
							StopPlayerMotion(player);
							SetPushActionState(&player->mPush, 1);
							SetPlayerActionTarget(&player->mPush, object);
							SetPushTargetState(&player->mPush, 0);
						}
					}
				}
			}
		}
		if (!IsEventScriptActive(&gGame) && !(gGame.GetStatusFlags(0x400)) && player->mAttachmentRequest < 0
		    && (IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4))
		    && (IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0) && player->mLadder.IsState(0) && player->mRope.IsState(0)
		        && IsPushActionState(&player->mPush, 0) && IsTumbleActionState(&player->mTumble, 0) && player->mCopter.IsState(0)
		        && IsPopperActionState(&player->mPopper, 0) && IsRadarActionState(&player->mRadar, 0))) {
			if (IsPlayerAttachmentEquipped(player, 0)) {
				if (!(gGame.GetStatusFlags(0x100))) {
					if (player->mPlug.mConnection && ((pad->mTrigger & 0x0001000000000010ULL) || (pad->mTrigger & 0x0002000000000020ULL))) {
						if (player->mLift.mPlugTarget) {
							TryStartObjectEvent(&gGame, player->mLift.mPlugTarget->GetEventScript(), player->mLift.mPlugTarget, -1, -1);
							StopPlayerMotion(player);
							speed = 0;
						}
					} else if (IsLiftActionState(&player->mLift, 0) && IsPushActionState(&player->mPush, 0) && !player->mPlug.mConnection
					           && player->mPreviousContactObject < 0 && (pad->mButton & 0x0001000000000010ULL))
						player->mLiftPlugFlags |= 0x80;
				}
			} else if (IsPlayerAttachmentEquipped(player, 1)) {
				if ((pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x100))) {
					SetCopterActionState(&player->mCopter, 3);
					player->SetAnim(39, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
					PlayCopterFlightAnimation(&player->mCopterObj);
					StopPlayerMotion(player);
				}
			} else if (IsPlayerAttachmentEquipped(player, 2)) {
				s32 state = 0;
				if (pad->mTrigger & 0x0001000000000010ULL)
					state = 7;
				if (state != 0) {
					player->mPopper.mState = state;
					SetObjectVectorTarget((CObjVec*)&player->mMoveRotate, player->mMoveRotate);
				}
			} else if (IsPlayerAttachmentEquipped(player, 3)) {
				if ((pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x100))) {
					player->mRadar.mState = 3;
					StartPlayerRadarScan(&player->mRadarObj);
				}
			} else if (IsPlayerAttachmentEquipped(player, 4) && !IsLiftActionState(&player->mLift, 0)
			           && IsCarryingToothbrush(&player->mLift)) {
				if ((pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x100)))
					player->mLift.mState = 28;
			} else if (IsPlayerAttachmentEquipped(player, 5) && !IsLiftActionState(&player->mLift, 0) && IsCarryingSpoon(&player->mLift)) {
				if ((pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x100)) && player->GetAnimId() != 0x8ae
				    && player->GetAnimId() != 0x155 && player->GetAnimId() != 0x156 && player->GetAnimId() != 0x157)
					player->mLift.mState = 32;
			} else if (IsPlayerAttachmentEquipped(player, 6) && !IsLiftActionState(&player->mLift, 0) && IsCarryingMug(&player->mLift)) {
				if ((pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x100)))
					player->mLift.mState = 34;
			} else if (IsPlayerAttachmentEquipped(player, 7) && !IsLiftActionState(&player->mLift, 0)
			           && IsCarryingSquirter(&player->mLift)) {
				if ((pad->mTrigger & 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x100)))
					player->mLift.mState = 38;
			} else
				IsPlayerAttachmentEquipped(player, 8);
		}
	}
	if (player->mLiftPlugFlags & 0x80) {
		BOOL lift = FALSE;
		if (player->mAPressed)
			player->mPressTimer += frames;
		else {
			player->mPressTimer = 0;
			player->mAPressed   = (pad->mTrigger & 0x0001000000000010ULL) != 0;
		}
		if ((player->mLiftPlugFlags & 2) && player->mPressTimer >= gRefreshRate * ((s32)GetInteractionParameter(3) / 100.f)) {
			if (player->mAPressed)
				lift = TRUE;
		} else if (player->mLiftPlugFlags & 1) {
			CVec joint = player->mPlug.GetWorldPos("plug_model");
			f32 angle  = WrapPlayerActionAngle(player->mMoveRotate.y - GetHeadingBetweenPositions(&player->mMoveTranslate, &joint));
			if ((angle < PI * .5f || angle > PI * 1.5f) && player->mAPressed)
				lift = TRUE;
		} else if (!(player->mLiftPlugFlags & 1) && !(player->mLiftPlugFlags & 2))
			lift = TRUE;
		if (lift) {
			player->mLift.mState = 1;
			SetPlayerActionTarget(&player->mLift, &player->mPlug);
			player->mLift.mTargetState = 0;
			player->mPressTimer        = 0;
		}
	} else
		player->mAPressed = player->mPressTimer = 0;
	if (IsPlayerAttachmentEquipped(player, 2) && !IsEventScriptActive(&gGame)
	    && (IsPopperActionState(&player->mPopper, 7) || IsPopperActionState(&player->mPopper, 8))
	    && IsPopperFireAnimationSelected(&player->mPopperObj) && (pad->mTrigger & 0x0001000000000010ULL))
		player->mPopper.mState = 5;
	if (gWiiPointer.Check(0x40) && !IsEventScriptActive(&gGame) && !(gGame.GetStatusFlags(0x400)) && player->mAttachmentRequest < 0
	    && !(gGame.GetStatusFlags(0x20)) && !(gGame.GetStatusFlags(0x100))
	    && (IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4))
	    && (IsHangActionState(&player->mHang, 0) || IsHangActionState(&player->mHang, 5)) && player->mJump.IsState(0)
	    && (player->mLadder.IsState(0) || player->mLadder.IsState(5)) && (player->mRope.IsState(0) || player->mRope.IsState(5))
	    && (IsPushActionState(&player->mPush, 0) || IsPushActionState(&player->mPush, 2)) && IsTumbleActionState(&player->mTumble, 0)
	    && player->mCopter.IsState(0) && IsPopperActionState(&player->mPopper, 0) && IsRadarActionState(&player->mRadar, 0))
		TryStartObjectEvent(&gGame, GetStageZButtonScript(), NULL, -1, -1);
	if (player->mPreviousContactObject >= 0) {
		BOOL clear = FALSE;
		if (IsEventScriptActive(&gGame) || (gGame.GetStatusFlags(0x400))
		    || !(IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4))
		    || !(IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0) && player->mLadder.IsState(0) && player->mRope.IsState(0)
		         && IsPushActionState(&player->mPush, 0) && IsTumbleActionState(&player->mTumble, 0) && player->mCopter.IsState(0)
		         && IsPopperActionState(&player->mPopper, 0) && IsRadarActionState(&player->mRadar, 0)))
			clear = TRUE;
		else if (player->mHitObjectIndex >= 0 && player->mHitObjectIndex != player->mFloorContactObjects[0]) {
			// he touches something he does not stand on: both arms clear it
			if (player->mPreviousContactObject != player->mHitObjectIndex
			    || player->mLastContactFloorIndex != GetGameObjectByIndex(&gGame, player->mHitObjectIndex)->mSelectedFloorIndex)
				clear = TRUE;
			else if (player->mPreviousContactObject == player->mHitObjectIndex
			         && player->mLastContactFloorIndex == GetGameObjectByIndex(&gGame, player->mHitObjectIndex)->mSelectedFloorIndex)
				clear = TRUE;
		} else if (player->mHitObjectIndex >= 0 && player->mHitObjectIndex == player->mFloorContactObjects[0]
		           && player->mPreviousContactObject == player->mHitObjectIndex
		           && player->mLastContactFloorIndex == GetGameObjectByIndex(&gGame, player->mHitObjectIndex)->mSelectedFloorIndex)
			clear = TRUE;
		if (!clear && PSVECDistance(&player->mMoveTranslate, &player->mAutoActionStart) <= 0.09f && ++player->mAutoActionFrames > 1) {
			clear = TRUE;
		}
		player->mAutoActionStart = player->mMoveTranslate;
		XObj* object             = GetGameObjectByIndex(&gGame, player->mPreviousContactObject);
		if (!fn_800CDDAC(object) || !object->mStatus.Check(0x10000)) {
			clear = TRUE;
		} else {
			Vec position = *object->GetPos();
			if (player->mContactPos.x != position.x || player->mContactPos.y != position.y || player->mContactPos.z != position.z)
				clear = TRUE;
		}
		if (clear) {
			player->mPreviousContactObject = -1;
			player->mNearDistance          = 2;
		}
	}
	player->mLift.HandleInput(*pad, speed);
	player->mHang.HandleInput(*pad, speed);
	player->mJump.HandleInput(*pad, speed);
	player->mLadder.HandleInput(*pad, speed);
	player->mRope.HandleInput(*pad, speed);
	player->mPush.HandleInput(*pad, speed);
	player->mTumble.HandleInput(*pad, speed);
	player->mCopter.HandleInput(*pad, speed);
	player->mPopper.HandleInput(*pad, speed);
	player->mRadar.HandleInput(*pad, speed);
	UpdatePlayerAttachmentRequest(player, &speed);
	UpdatePlayerEquipmentRings(&player->mMenu, frames);
	UpdateOXMenuTransition(&player->mOXMenu, frames);
	if (-1.f == speed)
		speed = 1.f;
	return speed;
}

// opens the yes/no marks
void OpenPlayerYesNoMenu(XObjChr* chr, s32 crossMask, s32 selectedIndex)
{
	if (!chr->mOXMenu.mStarted) {
		chr->mOXMenu.mStarted       = TRUE;
		chr->mOXMenu.mCrossMask     = crossMask;
		chr->mOXMenu.mStartRot      = chr->mOXMenu.mChr->mMoveRotate.y;
		chr->mOXMenu.mSelectedIndex = selectedIndex;
		SpinMarks(*chr);
		PlayWiiSoundEffect(&gGame.mSound, 0xF3, 1.0f, 0.0f);
		chr->mOXMenu.mChr->SetAnim(0x5D, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		gGame.SetStatusFlags(0x800ULL);
	}
}

// starts an object's event script unless chibi robo lies there out of battery
// NONMATCHING: the event block check, as in IsPlayerBlockingEvents
void TryStartObjectEvent(CGame* game, const void* script, XObj* owner, s16 first, s16 second)
{
	if (!IsEventBlocked(game->GetPlayer())) {
		StartOrQueueEventScript(&game->mEvt, (u8*)script, owner, first, second);
	}
}

BOOL IsObjectLiftable(const XObj* object)
{
	return TestStatus(object, 0x0000000100000000ULL);
}

BOOL IsObjectClimbableLedge(const XObj* object)
{
	return TestStatus(object, 0x0000000200000000ULL);
}

BOOL IsObjectLadder(const XObj* object)
{
	return TestStatus(object, 0x0000000800000000ULL);
}

// is position behind the object, within 60 degrees either side
BOOL IsPositionBehindObject(void*, const Vec* pos, XObj* object)
{
	CVec* objectPos = object->GetPos();
	f32 angle       = atan2(objectPos->x - pos->x, objectPos->z - pos->z);
	angle           = WrapAngle(angle - object->mMoveRotate.y);
	return angle >= 2.0f * PI / 3.0f && angle <= 4.0f * PI / 3.0f;
}

BOOL IsObjectRope(const XObj* object)
{
	return TestStatus(object, 0x0000001000000000ULL);
}

// a fourth contact kind after ladder and rope, the GameCube's fn_800B1E04; it always says no
s32 fn_800D5680(void*)
{
	return 0;
}

BOOL IsObjectPushable(const XObj* object)
{
	return TestStatus(object, 0x0000008000000000ULL);
}

BOOL IsObjectPushableFromBack(const XObj*)
{
	return false;
}

// the heading out of the object across one floor's edge, from point
// NONMATCHING: retail reads point->y ahead of the object's position, the rest is the same
f32 GetObjectEdgeOutwardYaw(const XObj* object, Vec* point, s32 index)
{
	f32 height = point->y;
	Vec first  = FirstEdgePoint(object, index, height);
	Vec second = SecondEdgePoint(object, index, height);
	CVec direction;
	GetOutwardPerpendicularToEdge(point, &first, &second, &direction);
	f32 angle = atan2(direction.x, direction.z);
	angle     = WrapAngle(angle);
	return angle;
}

CVec* GetObjectPreviousMoveTranslation(XObj* object)
{
	return &object->mLastPos;
}

void SetObjectVectorTargetX(CObjVec* value, f32 x)
{
	value->mTarget.x = x;
}

void SetObjectVectorTargetZ(CObjVec* value, f32 z)
{
	value->mTarget.z = z;
}

f32 GetVectorMagnitude(const Vec* value)
{
	return PSVECMag((Vec*)value);
}

Vec* GetObjectVectorCurrent(CObjVec* value)
{
	return &value->mValue;
}

void SetObjectXAndTarget(CObjVec* value, f32 x)
{
	value->mValue.x  = x;
	value->mTarget.x = x;
}

void SetObjectZAndTarget(CObjVec* value, f32 z)
{
	value->mValue.z  = z;
	value->mTarget.z = z;
}

void* GetMapPoolEntry(const CGame* game, s32 index)
{
	s32 stride  = game->mXObjs.mPools[3].mStride;
	u8* entries = game->mXObjs.mPools[3].mObjects;
	return entries + index * stride;
}

BOOL CanFallDuringHangAction(const XActHang* act)
{
	return (act->mState == 0 || act->mState == 10);
}

BOOL CanFallDuringJumpAction(const XAction* act)
{
	return act->IsState(0) || act->IsState(2) || act->IsState(3) || act->IsState(4) || act->IsState(17);
}

BOOL CanFallDuringCopterAction(const XAction* act)
{
	return act->IsState(0) || act->IsState(3) || act->IsState(4) || act->IsState(7) || act->IsState(8) || act->IsState(5) || act->IsState(6)
	    || act->IsState(9);
}

u32 CheckCurrentStageFlags(const CGame* game, u32 mask)
{
	return CheckStageFlag(game->mStage, mask);
}

// the object id of the placement, -1 without one, as XObj::GetKind reads it
s32 fn_800DBD44(const AttrInfo* attr)
{
	return attr->mPlacement != NULL ? attr->mPlacement->mObjectId : -1;
}

AttrInfo* fn_800DBD60(XObj* object)
{
	return &object->mAttr;
}

BOOL fn_800DBD68(const XObj* object)
{
	return (object->mStatus.mFlags & 0x10001) == 0x10001;
}

// the map floor under pos, the search starting where the last hit was
BOOL FindMapFloorBelow(XObjMap* map, const Vec* pos, const XObjMapHit* last, XObjMapHit* hit)
{
	return fn_800C98E0(map, pos, last->mTriangle, hit);
}

// how far apart two positions are, seen from above
f32 GetHorizontalDistance(const Vec* a, const Vec* b)
{
	f32 dx = a->x - b->x;
	f32 dz = a->z - b->z;
	return nw4r::math::FSqrt(dx * dx + dz * dz);
}

f32 GetObjectFloorXZExtent(const XObj* object, s32 index)
{
	return object->mFloorXZExtent[index];
}

BOOL HasObjectCustomLedgeHeight(const XObj* object)
{
	return TestStatus(object, 0x0000002000000000ULL);
}

s32 GetStageObjectCount(const CGame* game)
{
	return game->mXObjs.mObjectCount;
}

f32 GetHeadingBetweenPositions(const Vec* from, const Vec* to)
{
	return atan2(to->x - from->x, to->z - from->z);
}

u32 GetPlayerActionMoveDirection(const XAction* action)
{
	return action->mMoveDirection;
}

void SetObjectVectorAndTargetXYZ(CObjVec* value, f32 x, f32 y, f32 z)
{
	value->mValue.x  = x;
	value->mValue.y  = y;
	value->mValue.z  = z;
	value->mTarget.x = x;
	value->mTarget.y = y;
	value->mTarget.z = z;
}

void SetObjectVelocity(CObjVec* value, f32 x, f32 y, f32 z)
{
	value->mSpeed.Set(x, y, z);
}

void ResetPlayerHeadOffset(XObjChr* chr)
{
	chr->mHeadOffset      = 5.0f;
	chr->mHeadOffsetReady = 0;
}

BOOL IsPlayerActionMoveDirection(const XAction* action, s32 wanted)
{
	return action->mMoveDirection == wanted;
}

f32 GetObjectMaxFloorHeight(XObj* object)
{
	return object->mMaxFloorHeight;
}

void ReleasePlayerLiftTarget(XObjChr* chr)
{
	XObj* target = chr->mLift.mTarget;
	if (target != NULL) {
		target->mStatus.mFlags &= ~0x0400000000000000ULL;
		chr->mLift.mTarget = NULL;
	}
	chr->mLift.mState = 0;
}

f32 GetSelectedFloorHeight(const XObj* object)
{
	return object->mSelectedFloorHeight;
}

void SetHangActionState(XAction* act, s32 state)
{
	act->mState = state;
}

void SetPushTargetState(XAction* act, s32 value)
{
	act->mTargetState = value;
}

void SetCopterActionState(XAction* action, s32 state)
{
	action->mState = state;
}

void SetObjectVectorTarget(CObjVec* value, const Vec& target)
{
	value->mTarget.Set(target);
}

f32 PlayerActionSine(f32 angle)
{
	return sin(angle);
}

f32 GetPlayerMoveSpeedScale(const XObjChr* chr)
{
	return chr->mMoveSpeedScale;
}

f32 PlayerActionCosine(f32 angle)
{
	return cos(angle);
}

void SetVectorX(CVec* value, f32 x)
{
	value->x = x;
}

void SetVectorZ(CVec* value, f32 z)
{
	value->z = z;
}

CVec* GetObjectVectorSpeed(CObjVec* value)
{
	return &value->mSpeed;
}

void SetObjectVectorSpeedX(CObjVec* value, f32 x)
{
	value->mSpeed.x = x;
}

void SetObjectVectorSpeedZ(CObjVec* value, f32 z)
{
	value->mSpeed.z = z;
}

Vec* GetHangFloorCenter(XActHang* act)
{
	return &act->mFloorCenter;
}

f32 GetHangDistance(const XActHang* act)
{
	return act->mDistance;
}

void SetTumbleStateAndFade(XObjChr* chr, s32 state, BOOL restart)
{
	chr->mTumble.mState = state;
	if (restart) {
		chr->mTumble.mFade.mActive = TRUE;
		chr->mTumble.mFade.mAmount = 0.0f;
	}
}

XObjFloor** GetObjectFloorTableAddress(XObj* object)
{
	return &object->mFloors;
}

void SetObjectVectorAndTargetFromVec(CObjVec* value, const Vec& v)
{
	f32 z = v.z, y = v.y, x = v.x;
	value->mValue.x  = x;
	value->mValue.y  = y;
	value->mValue.z  = z;
	value->mTarget.x = x;
	value->mTarget.y = y;
	value->mTarget.z = z;
}

void SetObjectVerticalSpeed(CObjVec* value, f32 y)
{
	value->mSpeed.y = y;
}

BOOL CanFallDuringLadderAction(const XAction* act)
{
	return act->IsState(0) || act->IsState(10) || act->IsState(11);
}

BOOL CanFallDuringRopeAction(const XAction* act)
{
	return act->IsState(0) || act->IsState(9) || act->IsState(10) || act->IsState(11);
}

BOOL CanFallDuringTumbleAction(const XAction* act)
{
	return !(act->mState == 8 || act->mState == 9);
}

BOOL CanFallDuringPopperAction(const XAction*)
{
	return true;
}

BOOL CanFallDuringRadarAction(const XAction*)
{
	return true;
}

CVec* NormalizeVectorInPlace(CVec* value)
{
	PSVECNormalize(value, value);
	return value;
}

BOOL CanLiftActionSlideOnSlope(const XAction*)
{
	return true;
}

BOOL IsHangActionIdle(const XAction* act)
{
	return (u8)(act->mState == 0);
}

BOOL CanJumpActionSlideOnSlope(const XAction* act)
{
	return act->mState == 0 || act->mState == 4;
}

BOOL CanLadderActionSlideOnSlope(const XAction* act)
{
	return act->mState == 0 || act->mState == 11;
}

BOOL CanRopeActionSlideOnSlope(const XAction* act)
{
	return act->mState == 0 || act->mState == 10;
}

BOOL CanPushActionSlideOnSlope(const XAction*)
{
	return true;
}

BOOL CanTumbleActionSlideOnSlope(const XAction*)
{
	return true;
}

BOOL CanCopterActionSlideOnSlope(const XAction* act)
{
	return act->IsState(0) || act->IsState(6) || act->IsState(9);
}

BOOL CanPopperActionSlideOnSlope(const XAction*)
{
	return true;
}

BOOL CanRadarActionSlideOnSlope(const XAction*)
{
	return true;
}

Vec GetFloorExtent(XObjFloor* const* floors, s32 index)
{
	Vec extent = { (*floors)[index].mExtent[0] / 100.0f, (*floors)[index].mExtent[1] / 100.0f, (*floors)[index].mExtent[2] / 100.0f };
	return extent;
}

Vec GetFloorCenterOffset(XObjFloor* const* floors, s32 index)
{
	Vec offset = { (*floors)[index].mCenterOffset[0] / 100.0f, (*floors)[index].mCenterOffset[1] / 100.0f,
		           (*floors)[index].mCenterOffset[2] / 100.0f };
	return offset;
}

XObj* GetDrawListObject(const CGame* game, s32 list, s32 index)
{
	return (XObj*)game->mDrawLists[list].mRefs[index].mObj;
}

s32 GetDrawListIndex(const CGame* game, s32 list, s32 index)
{
	return game->mDrawLists[list].mRefs[index].mIndex;
}

s32 GetDrawListCount(const CGame* game, s32 list)
{
	return game->mDrawLists[list].mCount;
}

// the direction square to bc pointing from a toward the line, so out of the triangle abc
void GetOutwardPerpendicularToEdge(Vec* a, Vec* b, Vec* c, Vec* out)
{
	Vec bc;
	Vec ba;
	Vec n;
	PSVECSubtract(b, c, &bc);
	PSVECSubtract(b, a, &ba);
	PSVECCrossProduct(&ba, &bc, &n);
	PSVECCrossProduct(&bc, &n, out);
}

f32 GetFloorYawRadians(XObjFloor* const* floors, s32 index)
{
	return DEG2RAD * (*floors)[index].mYawDegrees;
}

f32 GetObjectHitFloorHeight(const XObj* object)
{
	return object->mFloorHeights[object->mHitFloorIndex];
}

s32 GetActionTargetFloor(const XAction* action)
{
	return action->mTargetFloor;
}

BOOL CanFallDuringPushAction(const XAction*)
{
	return true;
}

void SetObjectTargetY(CObjVec* value, f32 y)
{
	value->mTarget.y = y;
}

f32 GetCopterDescentAcceleration()
{
	return (s32)GetCopterParameter(1) / 100.0f;
}

f32 GetCopterDescentSpeedLimit()
{
	return (s32)GetCopterParameter(2) / 100.0f;
}

s32 GetObjectPoolUsedCount(const CGame* game, s32 index)
{
	return game->mXObjs.mPools[index].mUsed;
}

BOOL IsPlayerLookMarkerVisible(const XObjChrLook* look)
{
	return look->mFade > 0.0f;
}

void DisablePlayerLook(XObjChrLook* look)
{
	look->mActive = FALSE;
}

void EnablePlayerLook(XObjChrLook* look)
{
	look->mActive = TRUE;
	look->_30     = TRUE;
}

void SetPlayerLookMode(XObjChrLook* look, s32 mode)
{
	look->mMode = mode;
}

void SetLookTargetPosition(XObjChrLook* look, f32 x, f32 y, f32 z)
{
	Vec target;
	target.x      = x;
	target.y      = y;
	target.z      = z;
	look->mTarget = target;
}

void fn_800DBF70(XObjChrLook* look)
{
	look->_30 = FALSE;
}

BOOL IsObjectClimbableFromHang(XObj* object)
{
	return (u8)((object->mStatus.mFlags & 0x0000000400000000ULL) != 0);
}

f32 GetAutoActionHoldTime()
{
	return (f32)(s32)GetInteractionParameter(0) / 100.0f;
}

f32 GetAutoActionChargeRate()
{
	return (f32)(s32)GetInteractionParameter(1) / 100.0f;
}

f32 GetAutoActionSoftTiltCap()
{
	return (f32)(s32)GetInteractionParameter(2) / 100.0f;
}

void SetPlayerActionState(XAction* action, s32 state)
{
	action->mState = state;
}

void SetPlayerHangState(XObjChr* chr, s32 state, XObj* target)
{
	SetPlayerActionState(&chr->mHang, state);
	if (target != NULL) {
		SetPlayerActionTarget(&chr->mHang, target);
	}
}

void SetPlayerLadderState(XObjChr* chr, s32 state, XObj* target)
{
	SetPlayerActionState(&chr->mLadder, state);
	if (target != NULL) {
		SetPlayerActionTarget(&chr->mLadder, target);
	}
}

void SetPlayerRopeState(XObjChr* chr, s32 state, XObj* target)
{
	SetPlayerActionState(&chr->mRope, state);
	if (target != NULL) {
		SetPlayerActionTarget(&chr->mRope, target);
	}
}

XObj* GetGameObjectByIndex(const CGame* game, s32 index)
{
	return game->mXObjs.mObjects[index];
}

// NONMATCHING: the complete search and eligibility checks are present; aggregate return
// homes and float register/stack scheduling differ through the floor transform and probe loop
s32 FindNearbyPlayerInteraction(XObjChr* player, f32 extraRadius)
{
	f32 radius = player->mMoveScale.x * GetFloorExtent(&player->mFloors, 0).x;
	f32 height = player->mMoveScale.x * (GetFloorCenterOffset(&player->mFloors, 0).y + GetFloorExtent(&player->mFloors, 0).y);
	Mtx rotation;
	PSMTXRotRad(rotation, 'y', player->mMoveRotate.y);
	Vec offset = player->mMoveScale * GetFloorCenterOffset(&player->mFloors, 0);
	PSMTXMultVec(rotation, &offset, &offset);
	const f32 x    = player->mMoveTranslate.x;
	const f32 y    = player->mMoveTranslate.y;
	const f32 z    = player->mMoveTranslate.z;
	f32 minHeight  = 1.0f + y;
	f32 bestHeight = NAN;
	s32 best       = -1;
	CVec push, contact;
	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; i++) {
		XObj* object = gGame.mXObjs.mObjects[i];
		u64 flags    = object->mStatus.mFlags;
		if (!(flags & 1) || !(flags & 0x10000) || (flags & 0x10000000) || object == player || object->GetKind() >= 10000
		    || object->GetPool() == 7) {
			continue;
		}
		if (player->mFloorContactObjects[0] >= 0 && gGame.mXObjs.mObjects[player->mFloorContactObjects[0]] == object) {
			continue;
		}
		if ((flags & 0x0000020000000000ULL) || (flags & 0x100000) || (flags & 0x0002000000000000ULL)) {
			continue;
		}
		const Vec* objectPos = object->GetPos();
		f32 dx               = objectPos->x - x;
		f32 dz               = objectPos->z - z;
		if (nw4r::math::FSqrt(dz * dz + dx * dx) > 100.0f + (0.9f * radius + object->mFloorXZExtent[0])) {
			continue;
		}
		u32 hit = object->TestFloorCollision(&CVec(x, y, z), &CVec(x, y, z), radius + extraRadius, height, &push, &contact, 0, 0);
		if ((hit & 3) != 3) {
			continue;
		}
		SelectHighestActiveFloor(object);
		if (best < 0 || __fpclassifyf(bestHeight) == FP_NAN || object->mMaxFloorHeight > bestHeight) {
			BOOL eligible         = FALSE;
			Vec target            = object->mMoveTranslate + object->mEdges[object->mSelectedFloorIndex].mContactOffset;
			const CVec* playerPos = player->GetPos();
			f32 angle             = atan2(target.x - playerPos->x, target.z - playerPos->z);
			angle                 = WrapAngle(angle - player->mMoveRotate.y);
			if (angle <= HALF_PI || angle >= 3.0f * HALF_PI) {
				if (object->GetEventScript() != NULL) {
					eligible = TRUE;
				} else {
					if ((flags & 0x0000000100000000ULL) && object->mMaxFloorHeight > minHeight) {
						eligible = TRUE;
					}
					if (flags & 0x0000000800000000ULL) {
						if (object->mSelectedFloorIndex == 0 && object->mSelectedFloorHeight > player->mMaxFloorHeight
						    && IsPositionBehindObject(&player->mLadder, player->GetPos(), object)) {
							eligible = TRUE;
						}
					} else if ((flags & 0x0000001000000000ULL) && object->mSelectedFloorIndex == 0
					           && object->mSelectedFloorHeight > player->mMaxFloorHeight) {
						eligible = TRUE;
					}
				}
			}
			if (eligible) {
				bestHeight = object->mSelectedFloorHeight;
				best       = i;
			}
		}
	}
	return best;
}

CVec* GetCameraAngles(CCamera* camera)
{
	return &camera->mView.mAngle;
}

CPadOne* GetPadForPort(CGame* game, u8 port)
{
	return &gWiiPads[port];
}

u64 GetHeldPadButtons(const CPadOne* pad, u64 mask)
{
	return pad->mButton & mask;
}

BOOL IsActionTargetFloorId(const XAction* action, s32 wanted)
{
	return action->mTarget->mFloors[action->mTargetFloor].mId == wanted;
}

void* GetObjectFromPool(const CGame* game, s32 pool, s32 index)
{
	return game->mXObjs.mPools[pool].Get(index);
}

StagePlacement* GetIndexedCoordPlacement(const CoordInfo* info, s32 index)
{
	return info->mPlacement + index;
}

CoordInfo* GetObjectCoordInfo(XObj* object)
{
	return &object->mCoord;
}

static inline bool IsLiftDone(XObjChr* chr)
{
	bool ret = false;
	if (chr->mLift.mState == 4 && IsLiftTargetPlug(&chr->mLift)) {
		ret = true;
	}
	return ret;
}

// NONMATCHING: state 10's attachment request and the constant 20 use r0/r3 in the opposite roles;
// every instruction, switch arm and call otherwise matches
void UpdatePlayerAttachmentRequest(XObjChr* chr, f32* weight)
{
	if (chr->mAttachmentRequest < 0)
		return;
	switch (chr->mAttachmentStep) {
	case 0:
		if (IsLiftDone(chr)) {
			if (chr->mLift.mTarget != NULL) {
				chr->mLift.mTarget->mStatus.mFlags &= ~0x0400000000000000ULL;
				chr->mLift.mTarget = NULL;
			}
			chr->mLift.mState = 0;
		}
		switch (chr->mAttachment) {
		case 1:
			chr->mCopter.mState = 2;
			break;
		case 2:
			chr->mPopper.mState = 9;
			ResetPopperCharge(&chr->mPopper.mCharge);
			break;
		case 3:
			chr->mRadar.mState = 2;
			break;
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
			chr->mLift.mState = 20;
			break;
		default:
			if (IsCarryingToothbrush(&chr->mLift) || IsCarryingSpoon(&chr->mLift) || IsCarryingMug(&chr->mLift)
			    || IsCarryingSquirter(&chr->mLift))
				chr->mLift.mState = 20;
			break;
		}
		chr->mAttachmentStep = 10;
		// fall through
	case 10:
		if (chr->mCopter.mState == 0 && chr->mPopper.mState == 0 && chr->mRadar.mState == 0 && chr->mLift.mState == 0) {
			chr->mAttachmentStep = 20;
			chr->mAttachment     = chr->mAttachmentRequest;
		}
		break;
	case 15:
		chr->mAttachmentStep = 20;
		// fall through
	case 20:
		switch (chr->mAttachmentRequest) {
		case 1:
			chr->mCopter.mState = 1;
			break;
		case 2:
			chr->mPopper.mState = 1;
			break;
		case 3:
			chr->mRadar.mState = 1;
			break;
		case 4:
			if (chr->mScriptAttach == 0) {
				chr->mLift.mState         = 21;
				chr->mLift.mPendingItemId = 0x10;
			} else {
				chr->mLift.mState         = 25;
				chr->mLift.mPendingItemId = 0x10;
			}
			break;
		case 5:
			if (chr->mScriptAttach == 0) {
				chr->mLift.mState         = 21;
				chr->mLift.mPendingItemId = 0x15;
			} else {
				chr->mLift.mState         = 25;
				chr->mLift.mPendingItemId = 0x15;
			}
			break;
		case 6:
			if (chr->mScriptAttach == 0) {
				chr->mLift.mState         = 21;
				chr->mLift.mPendingItemId = 0x16;
			} else {
				chr->mLift.mState         = 25;
				chr->mLift.mPendingItemId = 0x16;
			}
			break;
		case 7:
			if (chr->mScriptAttach == 0) {
				chr->mLift.mState         = 21;
				chr->mLift.mPendingItemId = 0x38;
			} else {
				chr->mLift.mState         = 25;
				chr->mLift.mPendingItemId = 0x38;
			}
			break;
		case 8:
			chr->mAttachment = 0;
			break;
		}
		chr->mAttachmentStep = 30;
		chr->mScriptAttach   = 0;
		break;
	case 30:
		if (chr->mCopter.mState == 0 && chr->mPopper.mState == 0 && chr->mRadar.mState == 0
		    && (chr->mLift.mState == 0 || chr->mLift.mState == 4)) {
			chr->mAttachmentRequest = -1;
			chr->mAttachmentStep    = 0;
			chr->mScriptAttach      = 0;
			chr->mNextClimbType     = chr->mClimbType;
			chr->mClimbType         = 0;
		}
		break;
	}
	*weight = 0.0f;
}

// NONMATCHING: the complete movement, collision and interaction flow is present,
// including the Wii-only stage repairs and lift states; aggregate temporary homes,
// duplicated branch tails and register/schedule allocation still differ;
// this build also expands the Vec/CVec constructors, the Vec assignment, FSqrt and the four contact
// delta copies (CopyVecToCVec) that retail calls, retail sines and cosines the round-ledge facing once
// more and drops the results,
// and retail tests every marker bit with override calls of its own and, when no marker shows and he is
// not hanging, runs a chain of action state tests whose results it drops (left out, as in the GameCube code)
void UpdatePlayerMovementAndContacts(XObjChr* player, u32 frames, f32 speed, f32 direction)
{
	if (GetMaskedPlayerStatus(player, 0x80000000))
		return;
	CVec floor(0, 0, 0);
	{
		if (!player->mCopter.IsState(3) && !player->mCopter.IsState(4) && !player->mCopter.IsState(7) && !player->mCopter.IsState(8)
		    && !player->mCopter.IsState(5) && !(IsPushActionState(&player->mPush, 2) && HasPlayerActionTarget(&player->mPush))
		    && player->mFloorContactObjects[0] >= 0 && player->mFloorContactObjects[0] == player->mFloorContactObjects[1]) {
			{
				XObj* support     = GetGameObjectByIndex(&gGame, player->mFloorContactObjects[0]);
				const CVec& delta = *support->GetPos() - *GetObjectPreviousMoveTranslation(support);
				floor.Set(delta);
			}
		}
		player->mFloorContactObjects[1] = player->mFloorContactObjects[0];
		player->mFloorContactObjects[0] = -1;
	}
	CVec hang(0, 0, 0);
	{
		if (!IsHangActionState(&player->mHang, 0) && HasPlayerActionTarget(&player->mHang)) {
			XObj* support     = GetPlayerActionTarget(&player->mHang);
			const CVec& delta = *support->GetPos() - *GetObjectPreviousMoveTranslation(support);
			hang.Set(delta);
		}
	}
	CVec ladder(0, 0, 0);
	{
		if (!player->mLadder.IsState(0) && !player->mLadder.IsState(2) && !player->mLadder.IsState(3)
		    && HasPlayerActionTarget(&player->mLadder)) {
			XObj* target = GetPlayerActionTarget(&player->mLadder);
			if (player->mLadder.IsState(1)) {
				f32 previous = GetObjectPreviousMoveTranslation(target)->y;
				ladder.y     = target->GetPos()->y - previous;
			} else {
				const CVec& delta = *target->GetPos() - *GetObjectPreviousMoveTranslation(target);
				ladder.Set(delta);
			}
		}
	}
	CVec rope(0, 0, 0);
	{
		if (!player->mRope.IsState(0) && !player->mRope.IsState(2) && HasPlayerActionTarget(&player->mRope)) {
			XObj* target = GetPlayerActionTarget(&player->mRope);
			if (player->mRope.IsState(1) || player->mRope.IsState(3)) {
				f32 previous = GetObjectPreviousMoveTranslation(target)->y;
				rope.y       = target->GetPos()->y - previous;
			} else {
				const CVec& delta = *target->GetPos() - *GetObjectPreviousMoveTranslation(target);
				rope.Set(delta);
			}
		}
	}
	u32 movementFrames = frames;
	if (movementFrames > 2)
		movementFrames = 2;
	f32 targetX, targetZ;
	{
		if (__fpclassifyf(direction) != FP_NAN) {
			f32 angle = direction >= 0.0f ? direction : -direction;
			if (angle > TWO_PI)
				angle -= TWO_PI;
			if (sBlockedObstacleCount >= 1) {
				f32 scale = 1.0f - 0.15f * sBlockedObstacleCount;
				if (scale < 0.7f)
					scale = 0.7f;
				targetX = movementFrames * (scale * ((speed * PlayerActionSine(angle)) * GetPlayerMoveSpeedScale(player)));
				targetZ = movementFrames * (scale * ((speed * PlayerActionCosine(angle)) * GetPlayerMoveSpeedScale(player)));
			} else {
				targetX
				    = movementFrames * (fn_800E32B8(player, -1) * ((speed * PlayerActionSine(angle)) * GetPlayerMoveSpeedScale(player)));
				targetZ
				    = movementFrames * (fn_800E32B8(player, -1) * ((speed * PlayerActionCosine(angle)) * GetPlayerMoveSpeedScale(player)));
			}
		} else {
			targetX = targetZ = 0.0f;
		}
		if (fn_800D1748(player))
			targetX = targetZ = 0.0f;
		SetObjectVectorTargetX(&player->mMotion, targetX);
		SetObjectVectorTargetZ(&player->mMotion, targetZ);
		player->mMoveSpeed = GetVectorMagnitude(GetObjectVectorTarget(&player->mMotion)) / movementFrames;
		if (__fpclassifyf(player->mWalkHeading) != FP_NAN)
			player->mMoveSpeed = 2.8f * GetVectorMagnitude(GetObjectVectorSpeed((CObjVec*)&player->mMoveTranslate));
	}
	Vec savedRotation = player->mMoveRotate;
	{
		if (!IsHangActionState(&player->mHang, 0)) {
			if (IsHangActionState(&player->mHang, 5)) {
				SetObjectVectorSpeedX(&player->mMotion, 0);
				SetObjectVectorSpeedZ(&player->mMotion, 0);
				if (HasPlayerActionTarget(&player->mHang) && IsActionTargetFloorId(&player->mHang, 0)) {
					// on a round ledge he shuffles along the circle around its centre
					Vec center = *GetHangFloorCenter(&player->mHang);
					f32 radius = GetHangDistance(&player->mHang);
					f32 period = (TWO_PI * radius) / (0.3f * speed);
					f32 angle
					    = movementFrames * ((TWO_PI / period) * (s32)GetPlayerActionMoveDirection(&player->mHang)) + player->mMoveRotate.y;
					player->SetRotationY(WrapPlayerActionAngle(angle));
					f32 facing = PI + angle;
					SetVectorX(&player->mMotion.mValue, (radius * PlayerActionSine(facing) + center.x) - player->mMoveTranslate.x);
					SetVectorZ(&player->mMotion.mValue, (radius * PlayerActionCosine(facing) + center.z) - player->mMoveTranslate.z);
				} else {
					SetVectorX(&player->mMotion.mValue, targetX);
					SetVectorZ(&player->mMotion.mValue, targetZ);
				}
			} else {
				SetObjectVectorAndTargetXYZ(&player->mMotion, 0, 0, 0);
			}
		} else if (IsPushActionState(&player->mPush, 2)) {
			SetObjectVectorSpeedX(&player->mMotion, 0);
			SetObjectVectorSpeedZ(&player->mMotion, 0);
			s32 animation = player->GetAnimId();
			if (animation == 64 || animation == 65) {
				SetVectorX(&player->mMotion.mValue, targetX);
				SetVectorZ(&player->mMotion.mValue, targetZ);
			} else {
				SetVectorX(&player->mMotion.mValue, 0);
				SetVectorZ(&player->mMotion.mValue, 0);
			}
		} else if (!player->mRope.IsState(0)) {
			if (player->mRope.IsState(5)) {
				SetObjectVectorSpeedX(&player->mMotion, 0);
				SetObjectVectorSpeedZ(&player->mMotion, 0);
				SetVectorX(&player->mMotion.mValue, 0);
				SetVectorZ(&player->mMotion.mValue, 0);
				f32 sign = (s32)GetPlayerActionMoveDirection(&player->mRope);
				if (sign > 0)
					sign = 1;
				if (sign < 0)
					sign = -1;
				SetObjectYAndTarget((CObjVec*)&player->mMoveTranslate, player->mMoveTranslate.y + sign * (speed * movementFrames));
			} else {
				SetObjectVectorAndTargetXYZ(&player->mMotion, 0, 0, 0);
			}
		} else if (!player->mLadder.IsState(0)) {
			if (player->mLadder.IsState(5)) {
				SetObjectVectorSpeedX(&player->mMotion, 0);
				SetObjectVectorSpeedZ(&player->mMotion, 0);
				SetVectorX(&player->mMotion.mValue, 0);
				SetVectorZ(&player->mMotion.mValue, 0);
				f32 climbDir = (s32)GetPlayerActionMoveDirection(&player->mLadder);
				SetObjectYAndTarget((CObjVec*)&player->mMoveTranslate, player->mMoveTranslate.y + speed * climbDir);
			} else {
				SetObjectVectorAndTargetXYZ(&player->mMotion, 0, 0, 0);
			}
		} else {
			f32 step = (1.3f * 1.2f) * (0.05f * movementFrames);
			if (!(gGame.GetStatusFlags(0x100))) {
				Vec* current = GetObjectVectorCurrent(&player->mMotion);
				Vec* target  = GetObjectVectorTarget(&player->mMotion);
				f32 rate     = fn_800E32B8(player, -1);
				f32 distance = GetVectorDistance(current, target) / rate;
				if (distance >= 3.0f) {
					f32 difference = fn_800D1740(distance - 8.0f);
					step *= difference / 2.5f;
				}
			}
			SetObjectVectorSpeedX(&player->mMotion, step);
			SetObjectVectorSpeedZ(&player->mMotion, step);
		}
	}
	player->mMotion.Step(frames);
	{
		if (IsHangActionState(&player->mHang, 0) && player->mLadder.IsState(0) && player->mRope.IsState(0)
		    && IsPushActionState(&player->mPush, 0) && IsTumbleActionState(&player->mTumble, 0)) {
			if (IsEventScriptActive(&gGame)) {
				if (__fpclassifyf(direction) != FP_NAN && direction >= 0.0f)
					player->SetRotateY(direction, 0.20943952f);
			} else {
				f32 rate;
				{
					f32 current = WrapPlayerActionAngle(player->mMoveRotate.y);
					f32 desired;
					if (__fpclassifyf(direction) != FP_NAN && direction >= 0.0f)
						desired = WrapPlayerActionAngle(direction);
					else
						desired = WrapPlayerActionAngle(GetObjectVectorTarget((CObjVec*)&player->mMoveRotate)->y);
					f32 difference = fn_800D1740(desired - current);
					if (difference > 0.008726646f) {
						if (difference >= TWO_PI)
							difference -= TWO_PI;
						if (difference > PI) {
							if (desired < current)
								desired += TWO_PI;
							else
								desired -= TWO_PI;
						}
						f32 turn = fn_800D1740(desired - current);
						if (gGame.GetStatusFlags(0x400))
							rate = turn * 0.15f;
						else if (gGame.GetStatusFlags(0x800))
							rate = turn * 0.2f;
						else if (IsPlayerAttachmentEquipped(player, 2) || fn_800D1748(player))
							rate = turn * 0.1f;
						else
							rate = turn * 0.2f;
					} else {
						rate = DEG2RAD;
					}
				}
				if ((player->GetAnimId() == 0x895 || player->GetAnimId() == 0x152 || player->GetAnimId() == 0x154)
				    && (IsLiftActionState(&player->mLift, 28) || IsLiftActionState(&player->mLift, 29)
				        || IsLiftActionState(&player->mLift, 30) || IsLiftActionState(&player->mLift, 31)
				        || IsLiftActionState(&player->mLift, 4))) {
					SetObjectXAndTarget(&player->mMotion, 0);
					SetObjectZAndTarget(&player->mMotion, 0);
					if (player->GetAnimId() == 0x895 && __fpclassifyf(direction) != FP_NAN && direction >= 0.0f)
						player->SetRotateY(direction, 0.25f * rate);
				} else if (GetHeldPadButtons(GetPadForPort(&gGame, 0), 0x0001000000000010ULL) && !(gGame.GetStatusFlags(0x400))
				           && player->mJump.IsState(0) && (IsLiftActionState(&player->mLift, 4) || IsLiftActionState(&player->mLift, 29))
				           && (IsCarryingToothbrush(&player->mLift) || IsCarryingSpoon(&player->mLift)
				               || IsCarryingSquirter(&player->mLift))
				           && player->GetAnimId() != 0x8ae && player->GetAnimId() != 0x8af && player->GetAnimId() != 0x155
				           && player->GetAnimId() != 0x156 && player->GetAnimId() != 0x157) {
					SetObjectXAndTarget(&player->mMotion, 0.7f * player->mMotion.mValue.x);
					SetObjectZAndTarget(&player->mMotion, 0.7f * player->mMotion.mValue.z);
					player->mMoveSpeed = fn_800E32B8(player, -1);
					if (__fpclassifyf(direction) != FP_NAN && direction >= 0.0f) {
						f32 diff = WrapPlayerActionAngle(player->mMoveRotate.y - WrapPlayerActionAngle(direction));
						// he turns only toward a stick ahead of him; with the stick behind him he backs up (anim 0x12a) facing the same way
						if (diff < HALF_PI || diff >= 1.5f * PI)
							player->SetRotateY(direction, 0.25f * rate);
						if (player->mMoveSpeed > 0) {
							if (diff > HALF_PI && diff < 1.5f * PI)
								player->SetAnim(0x12a, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
							else
								player->SetAnim(3, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
						} else if (IsLiftActionState(&player->mLift, 29)) {
							player->SetAnim(0x153, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
						} else {
							player->SetAnim(17, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
						}
					} else {
						SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, player->mMoveRotate);
						if (IsLiftActionState(&player->mLift, 29))
							player->SetAnim(0x153, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
						else
							player->SetAnim(17, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
					}
				} else {
					if (__fpclassifyf(direction) != FP_NAN && direction >= 0.0f)
						player->SetRotateY(direction, rate);
					else
						SetObjectVerticalSpeed((CObjVec*)&player->mMoveRotate, rate);
					if (player->GetAnimId() == 0x12a)
						player->SetAnim(17, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				}
			}
		}
	}

	player->mMoveTranslate.y += rope.y + (ladder.y + (floor.y + hang.y));
	player->mSlopeMotion.Step(frames);
	void* map    = GetMapPoolEntry(&gGame, 0);
	Vec position = player->mMoveTranslate;
	{
		f32 dx = floor.x + 0.3f * player->mMotion.mValue.x;
		position.x += player->mSlopeMotion.mValue.x + (rope.x + (ladder.x + (hang.x + dx)));
		f32 dz = floor.z + 0.3f * player->mMotion.mValue.z;
		position.z += player->mSlopeMotion.mValue.z + (rope.z + (ladder.z + (hang.z + dz)));
	}
	{
		if (GetPlayerPlugConnection(&player->mPlug)) {
			if (!IsEventScriptActive(&gGame) && !IsGameMenuActive(&gGame) && !IsPlayerRingMenuOpen(&player->mMenu)
			    && CanFallDuringHangAction(&player->mHang) && CanFallDuringJumpAction(&player->mJump)
			    && CanFallDuringLadderAction(&player->mLadder) && CanFallDuringRopeAction(&player->mRope)
			    && IsPushActionState(&player->mPush, 0) && CanFallDuringTumbleAction(&player->mTumble)
			    && CanFallDuringCopterAction(&player->mCopter) && CanFallDuringPopperAction(&player->mPopper)
			    && CanFallDuringRadarAction(&player->mRadar)) {
				CVec pull((const Vec&)*GetPlayerPlugCordPull(&player->mPlug));
				CVec combined = player->mMotion.mValue + pull;
				combined.y    = 0;
				f32 strength  = GetVectorMagnitude(&pull);
				if (strength > 0.2f) {
					position.x += 0.2f * (pull.x * frames);
					position.z += 0.2f * (pull.z * frames);
					if (strength > 1 && GetVectorMagnitude(&combined) > 1
					    && (IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4))
					    && IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0) && player->mLadder.IsState(0)
					    && player->mRope.IsState(0) && IsPushActionState(&player->mPush, 0) && IsTumbleActionState(&player->mTumble, 0)
					    && player->mCopter.IsState(0)
					    && (IsPopperActionState(&player->mPopper, 0) || IsPopperActionState(&player->mPopper, 8)
					        || IsPopperActionState(&player->mPopper, 4))
					    && IsRadarActionState(&player->mRadar, 0))
						SpawnPlayerDust(player, player->GetPos());
				}
			}
			if (CheckCurrentStageFlags(&gGame, 1)) {
				f32 distance;
				{
					CVec joint = player->mPlug.GetWorldPos("cord_connect");
					distance   = GetVectorDistance(player->GetPos(), &joint);
				}
				if (distance >= 34 && !IsEventScriptActive(&gGame)) {
					PlayWiiSoundEffect(GetGameSound(&gGame), 0xA4, 1.0f, 0.0f);
					ResetPlayerPlugState(&player->mPlug, TRUE);
					if (IsLiftActionState(&player->mLift, 0) && IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0)
					    && player->mLadder.IsState(0) && player->mRope.IsState(0) && IsPushActionState(&player->mPush, 0)
					    && !IsPlayerAttachmentEquipped(player, 1) && !IsPlayerAttachmentEquipped(player, 2)
					    && !IsPlayerAttachmentEquipped(player, 3))
						SetTumbleStateAndFade(player, 7, FALSE);
				}
			}
		}
	}
	{
		if (GetVectorMagnitude(&player->_1C9A8) > 0 && !IsEventScriptActive(&gGame) && !IsGameMenuActive(&gGame)
		    && CanFallDuringHangAction(&player->mHang) && CanFallDuringJumpAction(&player->mJump)
		    && CanFallDuringLadderAction(&player->mLadder) && CanFallDuringRopeAction(&player->mRope)
		    && IsPushActionState(&player->mPush, 0) && CanFallDuringTumbleAction(&player->mTumble)
		    && CanFallDuringCopterAction(&player->mCopter) && CanFallDuringPopperAction(&player->mPopper)
		    && CanFallDuringRadarAction(&player->mRadar)) {
			CVec extPush  = player->_1C9A8;
			extPush.y     = 0;
			CVec combined = player->mMotion.mValue + extPush;
			combined.y    = 0;
			position.x += 0.1f * (extPush.x * frames);
			position.z += 0.1f * (extPush.z * frames);
			if (GetVectorMagnitude(&extPush) > 1 && GetVectorMagnitude(&combined) > 1 && IsLiftActionState(&player->mLift, 0)
			    && IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0) && player->mLadder.IsState(0)
			    && player->mRope.IsState(0) && IsPushActionState(&player->mPush, 0) && IsTumbleActionState(&player->mTumble, 0)
			    && player->mCopter.IsState(0) && IsPopperActionState(&player->mPopper, 0) && IsRadarActionState(&player->mRadar, 0))
				SpawnPlayerDust(player, player->GetPos());
		}
	}
	{
		BOOL hit = FindMapFloorBelow(static_cast<XObjMap*>(map), &position, &player->mFloorHit, &player->mFloorHit);
		if (hit) {
			fn_800DB958((XObjMap*)map, &player->mFloorHit, player->mFloorTriangle);
			SetVectorX(&player->mMoveTranslate, position.x);
			SetVectorZ(&player->mMoveTranslate, position.z);
			CVec normal;
			CalcTriangleNormal(&player->mFloorTriangle[0], &player->mFloorTriangle[1], &player->mFloorTriangle[2], &normal);
			NormalizeVectorInPlace(&normal);
			Vec down   = { 0, -1, 0 };
			Vec origin = { 0, 0, 0 };
			GetOutwardPerpendicularToEdge(&down, &origin, &normal, &player->mFloorSlope);
			{
				if (CanLiftActionSlideOnSlope(&player->mLift) && IsHangActionIdle(&player->mHang)
				    && CanJumpActionSlideOnSlope(&player->mJump) && CanLadderActionSlideOnSlope(&player->mLadder)
				    && CanRopeActionSlideOnSlope(&player->mRope) && CanPushActionSlideOnSlope(&player->mPush)
				    && CanTumbleActionSlideOnSlope(&player->mTumble) && CanCopterActionSlideOnSlope(&player->mCopter)
				    && CanPopperActionSlideOnSlope(&player->mPopper) && CanRadarActionSlideOnSlope(&player->mRadar)) {
					CVec slopeDir = player->mFloorSlope;
					if (GetVectorMagnitude(&slopeDir) > 0.3f) {
						f32 vertical = fn_800D1740(slopeDir.y);
						slopeDir.y   = 0;
						NormalizeVectorInPlace(&slopeDir);
						ScaleVectorInPlace(&slopeDir, -vertical);
						f32 slopeSpeed = 0.02f * GetVectorMagnitude(&slopeDir);
						if (slopeSpeed < 0.01f)
							slopeSpeed = 0.01f;
						SetObjectVelocity(&player->mSlopeMotion, slopeSpeed, slopeSpeed, slopeSpeed);
					} else {
						SetVectorComponents(&slopeDir, 0, 0, 0);
					}
					SetObjectVectorTarget(&player->mSlopeMotion, slopeDir);
				} else {
					SetObjectVectorAndTargetXYZ(&player->mSlopeMotion, 0, 0, 0);
				}
			}
			if (player->mFloorHit.mHeight > 1.0f + player->mMoveTranslate.y) {
				player->mFloorHit.mTriangle = -1;
				player->mFloorHit.mTrigon   = -1;
				player->mFloorHit.mHeight   = -1;
				SetVectorX(&player->mMoveTranslate, position.x);
				SetVectorZ(&player->mMoveTranslate, position.z);
				SetObjectVectorAndTargetXYZ(&player->mSlopeMotion, 0, 0, 0);
				SetVectorComponents(&player->mFloorSlope, 0, 0, 0);
			}
		} else {
			{
				player->mFloorHit.mTriangle = -1;
				player->mFloorHit.mTrigon   = -1;
				player->mFloorHit.mHeight   = -1;
				SetVectorX(&player->mMoveTranslate, position.x);
				SetVectorZ(&player->mMoveTranslate, position.z);
				SetObjectVectorAndTargetXYZ(&player->mSlopeMotion, 0, 0, 0);
				SetVectorComponents(&player->mFloorSlope, 0, 0, 0);
			}
		}
	}

	f32 radius, height;
	s32 liftState22;
	Mtx rotation;
	{
		radius      = player->mMoveScale.x * GetFloorExtent(&player->mFloors, 0).x;
		height      = player->mMoveScale.y * (GetFloorCenterOffset(&player->mFloors, 0).y + GetFloorExtent(&player->mFloors, 0).y);
		liftState22 = 0;
		if (IsCarryingMug(&player->mLift)) {
			Vec scale;
			HSD_MtxGetScale(player->GetWorldMtx(player->FindResNode("carry_obj_nll")), &scale);
			radius += 2.5f * scale.x;
			if (IsLiftActionState(&player->mLift, 23)) // lift state 23: he is taking the mug out
				liftState22 = 1;
		}
		PSMTXRotRad(rotation, 'y', player->mMoveRotate.y);
	}
	Vec offset = player->mMoveScale * GetFloorCenterOffset(&player->mFloors, 0);
	PSMTXMultVec(rotation, &offset, &offset);
	position         = player->mMoveTranslate;
	u32 contactFlags = 0;
	u32 queryFlags   = IsEventScriptActive(&gGame) ? 0 : 2;
	f32 floorHeight  = player->mFloorHit.mHeight;
	s32 floorIndex   = -1;
	BOOL canRise     = FALSE;
	CVec push, contact;
	sBlockedObstacleCount = 0;
	if (!player->mOnGround) {
		if (CanFallDuringHangAction(&player->mHang) || IsHangActionState(&player->mHang, 9)) {
			for (s32 i = 0; i < GetDrawListCount(&gGame, 0); ++i) {
				XObj* object = GetDrawListObject(&gGame, 0, i);
				if (!fn_800CDDAC(object) || !(GetMaskedObjectStatus(object, 0x10000))
				    || (GetMaskedObjectStatus(object, 0x0004000000100000ULL)) || player == object)
					continue;
				// what he pushes only counts while he stands on it
				if ((GetMaskedObjectStatus(object, 0x08000000)) && IsPushActionState(&player->mPush, 2)
				    && IsPlayerActionMoveDirection(&player->mPush, 1)) {
					s32 floorIdx = player->mFloorContactObjects[1];
					if (floorIdx < 0 || GetGameObjectByIndex(&gGame, floorIdx) != object)
						continue;
				}
				f32 range = 100.0f + (radius + GetObjectFloorXZExtent(object, 0));
				if (GetHorizontalDistance(object->GetPos(), &position) > range)
					continue;
				BOOL touched = false;
				// one floor per call: the cursor resumes after the floor that was hit and is -1 once all are tested
				for (s32 cursor = 0; cursor != -1;) {
					position.x = player->mMoveTranslate.x + offset.x;
					position.z = player->mMoveTranslate.z + offset.z;
					u32 hit;
					{
						CVec from(position), to(position);
						hit = object->TestFloorCollision(&from, &to, radius, height, &push, &contact, &cursor, queryFlags | 1);
					}
					if (hit & 1) {
						touched = true;
						f32 top = GetObjectHitFloorHeight(object);
						BOOL blocked;
						if (__fpclassifyf(top) == FP_NAN) {
							if (GetMaskedObjectStatus(object, 0x0002000000000000ULL)) {
								blocked = false;
							} else {
								blocked = true;
								if (liftState22 && GetMaskedObjectStatus(object, 0x4000) && !GetMaskedObjectStatus(object, 0x10))
									SetObjectStatusFlags(object, 0x10);
							}
						} else if (player->mMoveTranslate.y + 1.0f >= top) {
							blocked = false;
							if (top >= floorHeight) {
								floorHeight = top;
								floorIndex  = GetDrawListIndex(&gGame, 0, i);
							}
						} else {
							if (GetMaskedObjectStatus(object, 0x0002000000000000ULL)) {
								blocked = false;
							} else {
								blocked = true;
								if (liftState22 && GetMaskedObjectStatus(object, 0x4000) && !GetMaskedObjectStatus(object, 0x10))
									SetObjectStatusFlags(object, 0x10);
							}
						}
						if (blocked && GetMaskedPlayerStatusFlags(player, 1) && CanFallDuringLadderAction(&player->mLadder)
						    && CanFallDuringRopeAction(&player->mRope)) {
							if (IsPushActionState(&player->mPush, 2) && HasPlayerActionTarget(&player->mPush)) {
								SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos);
							} else {
								SetVectorX(&player->mMoveTranslate, contact.x - offset.x);
								SetVectorZ(&player->mMoveTranslate, contact.z - offset.z);
							}
						}
						if (blocked)
							++sBlockedObstacleCount;
					}
					contactFlags |= hit;
				}
				if (!touched && GetMaskedObjectStatus(object, 0x0002000000000000ULL))
					ClearObjectStatusFlags(object, 0x0002000000000000ULL);
			}
			// taking the mug out widens him: an object marked 0x10 above that he ends up more than 1.5 inside stops blocking
			// him (0x0002000000000000) until he is out of it
			if (liftState22) {
				for (s32 i = 0; i < GetDrawListCount(&gGame, 0); ++i) {
					XObj* object = GetDrawListObject(&gGame, 0, i);
					if (!(GetMaskedObjectStatus(object, 0x10)))
						continue;
					ClearObjectStatusFlags(object, 0x10ULL);
					for (s32 cursor = 0; cursor != -1;) {
						u32 hit = object->TestFloorCollision(&player->mMoveTranslate, &player->mMoveTranslate, radius, height, &push,
						                                     &contact, &cursor, 0);
						if ((hit & 3) != 3)
							continue;
						f32 top = GetObjectHitFloorHeight(object);
						if (__fpclassifyf(top) != FP_NAN && player->mMoveTranslate.y + 1.0f >= top)
							continue;
						u32 separated;
						{
							const CVec& difference = player->mMoveTranslate - contact;
							separated              = GetVectorMagnitude(&difference) > 1.5f;
						}
						if (separated)
							SetObjectStatusFlags(object, 0x0002000000000000ULL);
					}
				}
			}
		} else {
			if (IsHangActionState(&player->mHang, 5) && HasPlayerActionTarget(&player->mHang)) {
				f32 side  = player->mMoveRotate.y + HALF_PI * (s32)(0u - GetPlayerActionMoveDirection(&player->mHang));
				Vec joint = player->GetWorldPos("second_null");
				Vec body;
				body.x = joint.x + 3.0f * PlayerActionSine(side) - 2.5f * PlayerActionSine(player->mMoveRotate.y);
				body.z = joint.z + 3.0f * PlayerActionCosine(side) - 2.5f * PlayerActionCosine(player->mMoveRotate.y);
				body.y = player->mMoveTranslate.y + 1.0f;
				Vec lower, upper;
				lower.x       = joint.x + 3.0f * PlayerActionSine(side);
				lower.z       = joint.z + 3.0f * PlayerActionCosine(side);
				lower.y       = joint.y - 1.0f;
				upper.x       = joint.x + 3.0f * PlayerActionSine(side);
				upper.z       = joint.z + 3.0f * PlayerActionCosine(side);
				upper.y       = joint.y + 0.5f;
				u32 supported = false;
				for (s32 i = 0; i < GetDrawListCount(&gGame, 0); ++i) {
					XObj* object = GetDrawListObject(&gGame, 0, i);

					if (!fn_800CDDAC(object) || !(GetMaskedObjectStatus(object, 0x10000))
					    || (GetMaskedObjectStatus(object, 0x0004000000100000ULL)))
						continue;
					if ((s16)GetObjectCategory(object) == 7 || (s16)GetObjectCategory(object) == 20 || player == object)
						continue;
					f32 range = 100.0f + (radius + GetObjectFloorXZExtent(object, 0));
					if (GetHorizontalDistance(object->GetPos(), &body) <= range) {
						u32 bodyHit;
						{
							CVec from(body), to(body);
							bodyHit = object->TestFloorCollision(&from, &to, 0.5f, height, &push, &contact, 0, 0);
						}
						if ((bodyHit & 3) == 3) {
							SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos + hang);
							SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, savedRotation);
							supported = true; // already put back
							break;
						}
						u32 upperHit;
						{
							CVec from(upper), to(upper);
							upperHit = object->TestFloorCollision(&from, &to, 0.1f, 0.1f, &push, &contact, 0, 0);
						}
						if ((upperHit & 3) == 3) {
							SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos + hang);
							SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, savedRotation);
							supported = true; // already put back
							break;
						}
					}
					range = 100.0f + (radius + GetObjectFloorXZExtent(object, 0));
					if (GetHorizontalDistance(object->GetPos(), &lower) <= range) {
						u32 lowerHit;
						{
							CVec from(lower), to(lower);
							lowerHit = object->TestFloorCollision(&from, &to, 0.5f, 0.5f, &push, &contact, 0, 0);
						}
						if ((lowerHit & 3) == 3)
							supported |= lowerHit;
					}
				}
				if (!supported) {
					SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos + hang);
					SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, savedRotation);
				}
			}
		}
		if (IsPushActionState(&player->mPush, 2) && !IsPlayerActionMoveDirection(&player->mPush, 0)
		    && HasPlayerActionTarget(&player->mPush)) {
			XObj* target  = GetPlayerActionTarget(&player->mPush);
			Vec targetPos = *target->GetPos();
			f32 angle     = 0;
			if (IsPlayerActionMoveDirection(&player->mPush, 1))
				angle = GetObjectMoveRotation(player)->y;
			else if (IsPlayerActionMoveDirection(&player->mPush, -1))
				angle = PI + GetObjectMoveRotation(player)->y;
			targetPos.x += 2.5f * (0.4f * PlayerActionSine(angle));
			targetPos.z += 2.5f * (0.4f * PlayerActionCosine(angle));
			s32 index        = GetActionTargetFloor(&player->mPush);
			Vec scaledOffset = *target->GetScale() * GetFloorCenterOffset(GetObjectFloorTableAddress(target), index);
			index            = GetActionTargetFloor(&player->mPush);
			Vec extent       = *target->GetScale() * GetFloorExtent(GetObjectFloorTableAddress(target), index);
			index            = GetActionTargetFloor(&player->mPush);
			f32 yaw          = GetObjectMoveRotation(target)->y + GetFloorYawRadians(GetObjectFloorTableAddress(target), index);
			scaledOffset.y   = 0;
			if (IsActionTargetFloorId(&player->mPush, 2)) {
				extent.y *= (2.0f / nw4r::math::FSqrt(3.0f)) / 2.0f;
				extent.x *= (2.0f / nw4r::math::FSqrt(3.0f)) / 2.0f;
				extent.z *= (2.0f / nw4r::math::FSqrt(3.0f)) / 2.0f;
			}
			f32 boxHeight = 2.0f * extent.y;
			f32 boxRadius = extent.x;
			f32 boxDepth  = extent.z;
			Mtx translation, center, scale, rotation, transform;
			PSMTXTrans(translation, targetPos.x, targetPos.y, targetPos.z);
			PSMTXTrans(center, scaledOffset.x, scaledOffset.y, scaledOffset.z);
			PSMTXScale(scale, extent.x, extent.y, extent.z);
			PSMTXRotRad(rotation, 'y', yaw);
			PSMTXConcat(translation, rotation, transform);
			PSMTXConcat(transform, center, transform);
			PSMTXConcat(transform, scale, transform);
			Vec boxCenter = { 0, 0, 0 };
			PSMTXMultVec(transform, &boxCenter, &boxCenter);
			f32 ratio   = extent.x / extent.z;
			Vec boxRear = { 0, 0, -1.0f + ratio };
			PSMTXMultVec(transform, &boxRear, &boxRear);
			Vec boxFront = { 0, 0, 1.0f - ratio };
			PSMTXMultVec(transform, &boxFront, &boxFront);
			for (s32 i = 0; i < GetDrawListCount(&gGame, 0); ++i) {
				XObj* object = GetDrawListObject(&gGame, 0, i);

				if (!fn_800CDDAC(object) || !(GetMaskedObjectStatus(object, 0x10000)) || (GetMaskedObjectStatus(object, 0x08000000)))
					continue;
				if ((GetMaskedObjectStatus(object, 0x0004000000100000ULL)) && !(GetMaskedObjectStatus(object, 0x40000000)))
					continue;
				if ((s16)GetObjectCategory(object) == 7 || (s16)GetObjectCategory(object) == 20 || object == player)
					continue;
				if (GetPlayerActionTarget(&player->mPush) == object)
					continue;
				f32 range = 100.0f + (boxRadius + GetObjectFloorXZExtent(object, 0));
				if (GetHorizontalDistance(object->GetPos(), &boxCenter) > range)
					continue;
				{
					u32 hit;
					{
						CVec from(boxCenter), to(boxCenter);
						hit = object->TestFloorCollision(&from, &to, boxRadius, boxHeight, &push, &contact, 0, 0);
					}
					if ((hit & 3) == 3) {
						f32 top   = GetObjectHitFloorHeight(object);
						f32 delta = fn_800D1740(boxCenter.y - top);
						if (delta <= 1 && !GetMaskedObjectStatus(object, 0x40000000)) {
							GetPlayerActionTarget(&player->mPush)->SetTranslateY(top);
						} else if (fn_800DBD44(fn_800DBD60(object)) == 0x87 && top < boxCenter.y) {
						} else {
							SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos);
							SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, player->mLastRot);
							break;
						}
					}
				}
				if (boxDepth / boxRadius > 8.0f) {
					{
						u32 hit;
						{
							CVec from(boxRear), to(boxRear);
							hit = object->TestFloorCollision(&from, &to, boxRadius, boxHeight, &push, &contact, 0, 0);
						}
						if ((hit & 3) == 3) {
							f32 top   = GetObjectHitFloorHeight(object);
							f32 delta = fn_800D1740(boxCenter.y - top);
							if (delta <= 1 && !GetMaskedObjectStatus(object, 0x40000000)) {
								GetPlayerActionTarget(&player->mPush)->SetTranslateY(top);
							} else {
								SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos);
								SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, player->mLastRot);
								break;
							}
						}
					}
					{
						u32 hit;
						{
							CVec from(boxFront), to(boxFront);
							hit = object->TestFloorCollision(&from, &to, boxRadius, boxHeight, &push, &contact, 0, 0);
						}
						if ((hit & 3) == 3) {
							f32 top   = GetObjectHitFloorHeight(object);
							f32 delta = fn_800D1740(boxCenter.y - top);
							if (delta <= 1 && !GetMaskedObjectStatus(object, 0x40000000)) {
								GetPlayerActionTarget(&player->mPush)->SetTranslateY(top);
							} else {
								SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos);
								SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, player->mLastRot);
								break;
							}
						}
					}
				}
			}
		} else {
			if (player->mRope.IsState(5) && IsPlayerActionMoveDirection(&player->mRope, -1) && HasPlayerActionTarget(&player->mRope)) {
				CVec joint = player->GetJointWorldPos("second_null");
				Vec point;
				point.x = joint.x;
				point.z = joint.z;
				point.y = 9.0f + player->GetPos()->y;
				u32 hit;
				{
					CVec from(point), to(point);
					hit = GetPlayerActionTarget(&player->mRope)->TestFloorCollision(&from, &to, 0.5f, 0.5f, &push, &contact, 0, 0);
				}
				if ((hit & 3) != 3) {
					SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos + hang);
					SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveRotate, savedRotation);
				}
			}
		}
	} else {
		SetObjectVectorAndTargetXYZ(&player->mSlopeMotion, 0, 0, 0);
		SetVectorComponents(&player->mFloorSlope, 0, 0, 0);
	}
	if (1.0f + player->mMoveTranslate.y >= floorHeight)
		canRise = TRUE;
	if (!contactFlags)
		canRise = TRUE;
	if (floorIndex >= 0)
		player->mFloorSupport = GetGameObjectByIndex(&gGame, floorIndex);
	else
		player->mFloorSupport = static_cast<XObj*>(map);
	f32 distance = fn_800D1740(player->mMoveTranslate.y - floorHeight);
	if (distance <= 1 && floorIndex >= 0)
		player->mFloorContactObjects[0] = floorIndex;
	if (player->mFloorContactObjects[0] != player->mFloorContactObjects[1]) {
		fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit);
		if (fn_800D168C(&gGame, 0) == 9 && player->mFloorContactObjects[0] >= 0) {
			XObj* support = GetGameObjectByIndex(&gGame, player->mFloorContactObjects[0]);
			if (support != NULL && fn_800DBD68(support) && fn_800DBD44(fn_800DBD60(support)) == 0x376) {
				TryStartObjectEvent(&gGame, support->GetEventScript(), support, -1, -1);
			}
		}
	} else if (player->mCopter.IsState(4) || player->mCopter.IsState(7) || player->mCopter.IsState(8)) {
		fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit);
	}
	if (fn_800D168C(&gGame, 0) == 1) {
		if (player->mFloorContactObjects[0] == 0xAC || player->mFloorContactObjects[0] == 9) {
			fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit);
		}
	} else if (fn_800D168C(&gGame, 0) == 4) {
		if (player->mFloorSupport != NULL && fn_800DBD44(fn_800DBD60(player->mFloorSupport)) == 0x4A) {
			if (fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit) && position.y < player->mFloorHit.mHeight
			    && player->mFloorHit.mHeight >= 75.73f) {
				player->SetTranslateY(player->mFloorHit.mHeight);
			}
		} else if (player->mFloorContactObjects[0] == 0x16B) {
			fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit);
		}
	} else if (fn_800D168C(&gGame, 0) == 6) {
		if (player->mFloorSupport != NULL
		    && (fn_800DBD44(fn_800DBD60(player->mFloorSupport)) == 0x62 || fn_800DBD44(fn_800DBD60(player->mFloorSupport)) == 0x253)) {
			if (fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit) && position.y < player->mFloorHit.mHeight
			    && player->mFloorHit.mHeight >= 40.39f) {
				player->SetTranslateY(player->mFloorHit.mHeight);
			}
		} else if (player->mFloorContactObjects[0] == 0x2A || player->mFloorContactObjects[0] == 0xB0
		           || player->mFloorContactObjects[0] == 0xB1) {
			fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit);
		}
	} else if (fn_800D168C(&gGame, 0) == 18) {
		if (player->mFloorSupport != NULL
		    && (fn_800DBD44(fn_800DBD60(player->mFloorSupport)) == 0x62 || fn_800DBD44(fn_800DBD60(player->mFloorSupport)) == 0x253)) {
			if (fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit) && position.y < player->mFloorHit.mHeight
			    && player->mFloorHit.mHeight >= 40.39f) {
				player->SetTranslateY(player->mFloorHit.mHeight);
			}
		} else if (player->mFloorContactObjects[0] > 0x3C && player->mFloorContactObjects[0] < 0x3F) {
			fn_800C98E0((XObjMap*)map, &position, -1, &player->mFloorHit);
		}
	}

	if (floorHeight > player->mFloorHit.mHeight) {
		player->mFloorHit.mHeight = floorHeight;
		SetObjectVectorAndTargetXYZ(&player->mSlopeMotion, 0, 0, 0);
		SetVectorComponents(&player->mFloorSlope, 0, 0, 0);
	}
	CPadOne* pad = &player->mPad;
	if (!player->mOnGround) {
		if (player->mMoveTranslate.y == player->mFloorHit.mHeight) {
			SetObjectYAndTarget((CObjVec*)&player->mMoveTranslate, player->mFloorHit.mHeight);
			SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
		} else if (player->mMoveTranslate.y > player->mFloorHit.mHeight && CanFallDuringHangAction(&player->mHang)
		           && CanFallDuringJumpAction(&player->mJump) && CanFallDuringLadderAction(&player->mLadder)
		           && CanFallDuringRopeAction(&player->mRope) && CanFallDuringPushAction(&player->mPush)
		           && CanFallDuringTumbleAction(&player->mTumble) && CanFallDuringCopterAction(&player->mCopter)
		           && CanFallDuringPopperAction(&player->mPopper) && CanFallDuringRadarAction(&player->mRadar)
		           && GetMaskedPlayerStatusFlags(player, 2)) {
			SetObjectTargetY((CObjVec*)&player->mMoveTranslate, player->mFloorHit.mHeight);
			f32 speed;
			if (player->mCopter.IsState(4) || player->mCopter.IsState(7) || player->mCopter.IsState(8)) {
				f32 acceleration = GetCopterDescentAcceleration();
				f32 limit        = GetCopterDescentSpeedLimit();
				speed            = acceleration + GetObjectVectorSpeed((CObjVec*)&player->mMoveTranslate)->y;
				if (speed > limit)
					speed = limit;
			} else {
				speed = 0.15f + GetObjectVectorSpeed((CObjVec*)&player->mMoveTranslate)->y;
				if (speed > 10.0f)
					speed = 10.0f;
			}
			SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, speed);
			f32 drop = player->mMoveTranslate.y - player->mFloorHit.mHeight;
			if (speed > 0.1f && drop > 1) {
				if (!(player->mFloorContactObjects[0] >= 0
				      || (!IsLiftActionState(&player->mLift, 0) && !IsLiftActionState(&player->mLift, 4)
				          && !IsLiftActionState(&player->mLift, 29))
				      || !IsHangActionState(&player->mHang, 0) || !player->mJump.IsState(0) || !player->mLadder.IsState(0)
				      || !player->mRope.IsState(0) || !IsTumbleActionState(&player->mTumble, 0)
				      || (!player->mCopter.IsState(0) && !player->mCopter.IsState(3))
				      || (!IsPopperActionState(&player->mPopper, 0) && !IsPopperActionState(&player->mPopper, 8)
				          && !IsPopperActionState(&player->mPopper, 4))
				      || !IsRadarActionState(&player->mRadar, 0) || player->mAttachmentRequest >= 0)) {
					if (player->mCopter.IsState(3)) {
						SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
					} else {
						if (IsPlayerRingMenuOpen(&player->mMenu))
							ClosePlayerEquipmentRings(&player->mMenu, -1);
						if (!IsPushActionState(&player->mPush, 0))
							ReleasePushAction(&player->mPush);
						if (IsPlayerAttachmentEquipped(player, 1)) {
							SetCopterActionState(&player->mCopter, 4);
							SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
						} else {
							XObj* support = NULL;
							if (player->mFloorContactObjects[1] >= 0) {
								support         = GetGameObjectByIndex(&gGame, player->mFloorContactObjects[1]);
								s32 ledgeHeight = HasObjectCustomLedgeHeight(support) ? GetObjectPlacementParam(support, 0) : 12;
								if (!(drop > 0.5f + ledgeHeight))
									support = NULL;
							}
							if (support != NULL && IsObjectClimbableLedge(support)) {
								if (__fpclassifyf(player->mWalkHeading) == FP_NAN) {
									if (IsEventScriptActive(&gGame) || player->mSuits.mChangeStep) {
										SetObjectVectorAndTargetFromVec((CObjVec*)&player->mMoveTranslate, player->mLastPos);
										SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
										player->mFloorContactObjects[0] = player->mFloorContactObjects[1];
									} else if (player->GetAnimId() == 4 || player->GetAnimId() == 13 || player->GetAnimId() == 0x898
									           || player->GetAnimId() == 0x819) {
										SetPlayerHangState(player, 4, support);
									} else if (IsPlayerAttachmentEquipped(player, 2) || IsPlayerAttachmentEquipped(player, 3)
									           || !IsLiftActionState(&player->mLift, 0)) {
										SetPlayerHangState(player, 4, support);
									} else {
										if (!IsLiftActionState(&player->mLift, 0))
											ReleasePlayerLiftTarget(player);
										if (IsObjectLadder(support))
											SetPlayerLadderState(player, 3, support);
										else if (IsObjectRope(support))
											SetPlayerRopeState(player, 3, support);
										else
											SetPlayerHangState(player, 3, support);
									}
								}
							} else {
								SetPlayerActionState(&player->mJump, 2);
								SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
							}
						}
					}
				}
			}
		} else if (player->mMoveTranslate.y < player->mFloorHit.mHeight && canRise) {
			if (player->mRope.IsState(5)) {
				SetObjectYAndTarget((CObjVec*)&player->mMoveTranslate, player->mFloorHit.mHeight);
				SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
			} else if (player->mLadder.IsState(5)) {
				SetObjectYAndTarget((CObjVec*)&player->mMoveTranslate, player->mFloorHit.mHeight);
				SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
			} else {
				SetObjectTargetY((CObjVec*)&player->mMoveTranslate, player->mFloorHit.mHeight);
				f32 speed = 0.2f + GetObjectVectorSpeed((CObjVec*)&player->mMoveTranslate)->y;
				if (speed > 5)
					speed = 5;
				SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, speed);
			}
		} else {
			SetObjectVerticalSpeed((CObjVec*)&player->mMoveTranslate, 0);
		}
	}
	{
		if (!IsGameMenuActive(&gGame) && !(gGame.GetStatusFlags(0x100))
		    && (IsLiftActionState(&player->mLift, 0) || IsLiftActionState(&player->mLift, 4)) && IsHangActionState(&player->mHang, 0)
		    && player->mJump.IsState(0) && player->mLadder.IsState(0) && player->mRope.IsState(0) && IsPushActionState(&player->mPush, 0)
		    && IsTumbleActionState(&player->mTumble, 0) && player->mCopter.IsState(0)
		    && (IsPopperActionState(&player->mPopper, 0) || IsPopperActionState(&player->mPopper, 8)
		        || IsPopperActionState(&player->mPopper, 4))
		    && IsRadarActionState(&player->mRadar, 0)) {
			const Vec* current    = GetObjectVectorCurrent(&player->mMotion);
			const Vec* dustTarget = GetObjectVectorTarget(&player->mMotion);
			f32 rate              = fn_800E32B8(player, -1);
			f32 dustDistance      = GetVectorDistance(current, dustTarget) / rate;
			if (dustDistance >= 3.0f) {
				SpawnPlayerDust(player, player->GetPos());
				if (dustDistance >= 5.0f && !IsWiiSfxPlaying(GetGameSound(&gGame), 0x88))
					PlayWiiSoundEffect(GetGameSound(&gGame), 0x88, 255.0f, 0.0f);
			}
		}
	}
	if (fn_800D1764(player, 2) >= 1.0f) {
		SpawnPlayerDust(player, player->GetPos());
	}
	{
		Vec probePoint;
		probePoint.x    = (player->mMoveTranslate.x + offset.x) + (0.5f * radius) * PlayerActionSine(player->mMoveRotate.y);
		probePoint.z    = (player->mMoveTranslate.z + offset.z) + (0.5f * radius) * PlayerActionCosine(player->mMoveRotate.y);
		probePoint.y    = player->mMoveTranslate.y;
		f32 probeRadius = 0.9f * radius;
		player->mFloorContactObjects[2] = player->mActionObjectIndex = player->mHitObjectIndex = -1;
		f32 best = NAN, bestTagged = NAN;
		for (s32 i = 0; i < GetStageObjectCount(&gGame); ++i) {
			XObj* object = GetGameObjectByIndex(&gGame, i);

			if (!fn_800CDDAC(object) || !(GetMaskedObjectStatus(object, 0x10000)) || GetMaskedObjectStatus(object, 0x0004000000000000ULL)
			    || GetMaskedObjectStatus(object, 0x0002000000000000ULL) || player == object)
				continue;
			if (GetHorizontalDistance(object->GetPos(), &probePoint) > 100.0f + (probeRadius + GetObjectFloorXZExtent(object, 0)))
				continue;
			u32 hit;
			{
				CVec from(probePoint), to(probePoint);
				hit = object->TestFloorCollision(&from, &to, probeRadius, height, &push, &contact, 0, queryFlags);
			}
			if ((hit & 3) == 3) {
				SelectHighestActiveFloor(object);
				if (player->mHitObjectIndex < 0 || __fpclassifyf(best) == FP_NAN || GetSelectedFloorHeight(object) > best) {
					player->mHitObjectIndex = i;
					best                    = GetSelectedFloorHeight(object);
					if (object->GetEventScript()
					    && (!GetMaskedObjectStatus(object, 0x20)
					        || (GetMaskedObjectStatus(object, 0x20) && IsLiftTargetPlug(&player->mLift)
					            && player->mHitObjectIndex != player->mFloorContactObjects[0])))
						player->mFloorContactObjects[2] = i;
				} else if (player->mFloorContactObjects[2] < 0 && object->GetEventScript()
				           && (!GetMaskedObjectStatus(object, 0x20)
				               || (GetMaskedObjectStatus(object, 0x20) && IsLiftTargetPlug(&player->mLift)
				                   && player->mFloorContactObjects[2] != player->mFloorContactObjects[0]))) {
					player->mFloorContactObjects[2] = i;
				}
				if ((player->mActionObjectIndex < 0 || __fpclassifyf(bestTagged) == FP_NAN || GetSelectedFloorHeight(object) > bestTagged)
				    && GetMaskedObjectStatus(object, 0x000000ff00000000ULL)) {
					player->mActionObjectIndex = i;
					bestTagged                 = GetSelectedFloorHeight(object);
				}
			} else {
				ClearObjectStatusFlags(object, 0x8000000000000000ULL);
			}
		}
		if (player->mFloorContactObjects[0] >= 0 && player->mHitObjectIndex < 0) {
			player->mHitObjectIndex = player->mFloorContactObjects[0];
			if (GetMaskedObjectStatus(GetGameObjectByIndex(&gGame, player->mHitObjectIndex), 0x000000ff00000000ULL))
				player->mActionObjectIndex = player->mHitObjectIndex;
		}
	}
	{
		player->mLetickerIndex = -1;
		if (!((player->mHitObjectIndex >= 0 && player->mHitObjectIndex != player->mFloorContactObjects[0])
		      || (player->mFloorContactObjects[2] >= 0 && player->mFloorContactObjects[2] != player->mFloorContactObjects[0])
		      || !IsLiftActionState(&player->mLift, 4) || !IsLiftTargetPlug(&player->mLift))) {
			for (s32 i = 0; i < GetObjectPoolUsedCount(&gGame, 9); ++i) {
				XObj* object = (XObj*)GetObjectFromPool(&gGame, 9, i);
				if (!fn_800CDDAC(object) || !GetMaskedObjectStatus(object, 0x10000) || !GetMaskedObjectStatus(object, 0x20)
				    || !object->GetEventScript())
					continue;
				if (GetVectorDistance(object->GetPos(), player->GetPos()) >= 18.0f)
					continue;
				f32 yaw   = GetObjectMoveRotation(object)->y;
				f32 angle = WrapPlayerActionAngle(GetHeadingBetweenPositions(object->GetPos(), player->GetPos()) - yaw);
				// he stands within 30 degrees of square to one of its four sides
				if (angle < 0.52359879f || angle > 5.7595863f || (angle > 1.04719758f && angle < 2.09439516f)
				    || (angle > 2.61799383f && angle < 3.66519141f) || (angle > 4.18879032f && angle < 5.23598766f)) {
					player->mLetickerIndex = GetIndexedCoordPlacement(GetObjectCoordInfo(object), 0) - GetStagePlacementByIndex(0);
					break;
				}
			}
		}
	}
	// available: actions the objects around him offer, 1 event, 2 push, 4 lift, 8 climb (japan), 0x10 ladder, 0x20 rope,
	// 0x40 never (fn_800D5680), 0x80 plug in; marker: the ones whose marker shows. actionMode: what a full gauge on target
	// starts, 1-3 jump up 4, 8 or 12.5, 4 grab a ledge, 5 climb up from a hang, 6 let go of it, 9 push (japan)
	s32 count                  = 0;
	player->mLook.mMarkerCount = 0;
	if (IsPlayerLookMarkerVisible(&player->mLook))
		++player->mLook.mMarkerCount;
	DisablePlayerLook(&player->mLook);
	u32 available       = 0;
	XObj* target        = NULL;
	s32 actionMode      = -1;
	u32 marker          = 0;
	BOOL markerOverride = FALSE;
	if (!IsEventScriptActive(&gGame) && !(gGame.GetStatusFlags(0x500)) && player->mAttachmentRequest < 0
	    && (IsLiftActionState(&player->mLift, 0) || (IsLiftActionState(&player->mLift, 4) && !IsCarryingMug(&player->mLift)))
	    && IsHangActionState(&player->mHang, 0) && player->mJump.IsState(0) && player->mLadder.IsState(0) && player->mRope.IsState(0)
	    && IsPushActionState(&player->mPush, 0) && IsTumbleActionState(&player->mTumble, 0) && player->mCopter.IsState(0)
	    && IsPopperActionState(&player->mPopper, 0) && IsRadarActionState(&player->mRadar, 0)) {
		{
			s32 index = player->mFloorContactObjects[2];
			if (index >= 0 && index != player->mFloorContactObjects[0]) {
				XObj* object = GetGameObjectByIndex(&gGame, index);
				if (!player->_0A70 || !GetMaskedObjectStatus(object, 0x100000)) {
					if (IsObjectLiftable(object))
						available |= 4;
					else if (GetMaskedObjectStatus(object, 0x0000010000000000ULL))
						available |= 1;
				}
				if (GetMaskedObjectStatus(object, 0x20) && IsLiftTargetPlug(&player->mLift)
				    && GetCharacterObjectApproachResult(player, object))
					available |= 0x80;
			} else if (index >= 0 && player->mFloorContactObjects[2] == player->mFloorContactObjects[0]
			           && player->mHitObjectIndex == player->mFloorContactObjects[2] && !player->_0A70) {
				XObj* object = GetGameObjectByIndex(&gGame, player->mFloorContactObjects[2]);
				if (GetMaskedObjectStatus(object, 0x0000010000000000ULL) && !GetMaskedObjectStatus(object, 0x0000100000000000ULL))
					available |= 1;
			}
		}
		{
			s32 index = player->mActionObjectIndex;
			if (index >= 0) {
				XObj* object = GetGameObjectByIndex(&gGame, index);
				if (IsObjectLiftable(object) && index != player->mFloorContactObjects[0])
					available |= 4;
				if (IsObjectPushable(object) && index != player->mFloorContactObjects[0]) {
					if (IsLiftActionState(&player->mLift, 0) || (IsLiftActionState(&player->mLift, 4) && IsLiftTargetPlug(&player->mLift)))
						available |= 2;
				} else if (IsObjectPushableFromBack(object) && index != player->mFloorContactObjects[0]) {
					f32 yaw   = GetObjectMoveRotation(object)->y;
					s32 edge  = GetSelectedFloorIndex(object);
					f32 angle = GetObjectEdgeOutwardYaw(object, player->GetPos(), edge) - yaw;
					// the edge he is at faces straight back, within 0.1 degrees
					if (angle > 3.13984752f && angle < 3.14333797f)
						available |= 2;
				}
				if (IsObjectClimbableLedge(object)) {
					f32 climbHeight = GetSelectedFloorHeight(object) - player->mMoveTranslate.y;
					if (climbHeight < 0.0f) {
						climbHeight = -climbHeight;
					}
					if (climbHeight != 0) {
						if (climbHeight >= 12 && climbHeight <= 12.5f) {
							if (IsLiftActionState(&player->mLift, 0)
							    || (IsLiftActionState(&player->mLift, 4) && !IsCarryingToothbrush(&player->mLift)
							        && !IsCarryingSpoon(&player->mLift) && !IsCarryingMug(&player->mLift)
							        && !IsCarryingSquirter(&player->mLift))) {
								target     = object;
								actionMode = 4;
							}
						} else {
							if (climbHeight <= 1) {
								// too low to need climbing
							} else if (climbHeight <= 4) {
								target     = object;
								actionMode = 1;
							} else if (climbHeight <= 8) {
								target     = object;
								actionMode = 2;
							} else if (climbHeight <= 12.5f) {
								target     = object;
								actionMode = 3;
							}
						}
					}
				} else if (IsObjectLadder(object)) {
					if (GetSelectedFloorIndex(object) == 0) {
						if (index == player->mFloorContactObjects[0]) {
							f32 facing = GetObjectMoveRotation(object)->y;
							f32 angle  = WrapPlayerActionAngle(GetObjectMoveRotation(player)->y - facing);
							if (angle <= HALF_PI || angle >= 1.5f * PI)
								available |= 0x10;
						} else {
							f32 playerHeight = GetObjectMaxFloorHeight(player);
							if (GetSelectedFloorHeight(object) > playerHeight
							    && IsPositionBehindObject(&player->mLadder, player->GetPos(), object))
								available |= 0x10;
						}
					}
				} else if (IsObjectRope(object)) {
					if (GetSelectedFloorIndex(object) == 0) {
						if (index == player->mFloorContactObjects[0]) {
							f32 facing = GetObjectMoveRotation(object)->y;
							f32 angle  = WrapPlayerActionAngle(GetObjectMoveRotation(player)->y - facing);
							if (angle <= HALF_PI || angle >= 1.5f * PI)
								available |= 0x20;
						} else {
							f32 playerHeight = GetObjectMaxFloorHeight(player);
							// a rope can be grabbed from any side
							if (GetSelectedFloorHeight(object) > playerHeight)
								available |= 0x20;
						}
					}
				} else if (fn_800D5680(object)) {
					available |= 0x40;
				}
				if ((GetMaskedObjectStatus(object, 0x20)) && IsLiftTargetPlug(&player->mLift) && index != player->mFloorContactObjects[0]
				    && GetCharacterObjectApproachResult(player, object))
					available |= 0x80;
				if (player->mGaugeTarget)
					player->mHitObjectIndex = player->mActionObjectIndex;
			}
		}
		{
			if (player->mLetickerIndex >= 0)
				available |= 0x80;
			if (!available && player->mHitObjectIndex >= 0
			    && !(player->mPreviousContactObject == player->mHitObjectIndex
			         && player->mLastContactFloorIndex == GetSelectedFloorIndex(GetGameObjectByIndex(&gGame, player->mHitObjectIndex)))
			    && player->mFloorContactObjects[2] >= 0
			    && !(player->mPreviousContactObject == player->mFloorContactObjects[2]
			         && player->mLastContactFloorIndex
			                == GetSelectedFloorIndex(GetGameObjectByIndex(&gGame, player->mFloorContactObjects[2])))) {
				player->mPreviousContactObject = -1;
				player->mNearDistance          = 2;
			}
			if (player->mFloorContactObjects[2] >= 0) {
				XObj* object = GetGameObjectByIndex(&gGame, player->mFloorContactObjects[2]);
				marker |= GetInteractionMarkers(object, available, 0xff);
				if (GetMaskedObjectStatus(object, 0x0000040000000000ULL))
					markerOverride = TRUE;
			}
			if (player->mHitObjectIndex >= 0) {
				XObj* object = GetGameObjectByIndex(&gGame, player->mHitObjectIndex);
				marker |= GetInteractionMarkers(object, available, 0xfe);
				if (GetMaskedObjectStatus(object, 0x0000040000000000ULL))
					markerOverride = TRUE;
			}
			if (player->mLetickerIndex >= 0) {
				XObj* object = GetGameObjectByIndex(&gGame, player->mLetickerIndex);
				marker |= GetInteractionMarkers(object, available, 0x80);
			}
		}
	}
	{
		if (marker & 0x1)
			++count;
		if (marker & 0x2)
			++count;
		if (marker & 0x4)
			++count;
		if (marker & 0x10)
			++count;
		if (marker & 0x20)
			++count;
		if (marker & 0x40)
			++count;
		if (marker & 0x80)
			++count;
		if (marker & 0x8)
			++count;
		if (count) {
			EnablePlayerLook(&player->mLook);
			if (marker & 0x80) {
				SetPlayerLookMode(&player->mLook, 0x72);
				SetLookTargetPosition(&player->mLook, 0, 0, 0);
			} else {
				SetPlayerLookMode(&player->mLook, 0x71);
				SetLookTargetPosition(&player->mLook, 0, 0, -0.52359879f);
			}
			s32 kind = -1;
			if (player->mHitObjectIndex >= 0) {
				XObj* object = GetGameObjectByIndex(&gGame, player->mHitObjectIndex);
				kind         = fn_800DBD44(fn_800DBD60(object));
			}
			if (IsPlayerAttachmentEquipped(player, 0)) {
				if (!markerOverride && !(available & 0x72)) {
					if (kind == 0x2D1 || kind == 0x249)
						DisablePlayerLook(&player->mLook);
					else
						fn_800DBF70(&player->mLook);
				}
			} else if (kind == 0x2D1 || kind == 0x249) {
				if (markerOverride)
					fn_800DBF70(&player->mLook);
				else
					DisablePlayerLook(&player->mLook);
			}
		} else {
			DisablePlayerLook(&player->mLook);
		}
	}
	if (count) {
		if (count > player->mLook.mMarkerCount)
			player->mLook.mMarkerCount = count;
	} else { // no marker: the stick and the buttons start an action
		if (!IsHangActionState(&player->mHang, 0)) {
			if (IsHangActionState(&player->mHang, 5) && (player->mStick[0] > 0) && HasPlayerActionTarget(&player->mHang)) {
				f32 angle = WrapPlayerActionAngle((player->mStick[2] + GetCameraAngles(gGame.GetCamera())->y) - player->mMoveRotate.y);
				// stick within 30 degrees of ahead climbs up, within 30 degrees of behind lets go
				if ((angle < 0.52359879f || angle > 5.7595863f) && IsObjectClimbableFromHang(GetPlayerActionTarget(&player->mHang))) {
					target     = GetPlayerActionTarget(&player->mHang);
					actionMode = 5;
				}
				if (angle > 2.61799383f && angle < 3.66519141f) {
					target     = GetPlayerActionTarget(&player->mHang);
					actionMode = 6;
				}
			}
		}
	}
	{
		if (!player->mOnGround && !gGame.GetStatusFlags(0x20)
		    && (IsPlayerAttachmentEquipped(player, 0) || IsPlayerAttachmentEquipped(player, 1) || IsPlayerAttachmentEquipped(player, 2)
		        || IsPlayerAttachmentEquipped(player, 3) || IsPlayerAttachmentEquipped(player, 4) || IsPlayerAttachmentEquipped(player, 5)
		        || IsPlayerAttachmentEquipped(player, 6) || IsPlayerAttachmentEquipped(player, 7)
		        || IsPlayerAttachmentEquipped(player, 8))) {
			f32 magnitude = GetControlStickMagnitude(pad);
			if (magnitude == 0 && player->mPreviousContactObject >= 0)
				magnitude = 0.8f;
			if (target && !GetMaskedObjectStatus(target, 0x0002000000000000ULL) && !GetHeldPadButtons(pad, 0x0002000000000020ULL)
			    && magnitude > 0) {
				f32 threshold = gRefreshRate * GetAutoActionHoldTime();
				if (target == player->mGaugeTarget) {
					if (GetAutoActionChargeRate() > 0)
						player->mGaugeTime += frames * GetAutoActionChargeRate();
					else
						player->mGaugeTime += magnitude * frames;
					f32 cap = GetAutoActionSoftTiltCap();
					if (cap > 0 && magnitude <= 0.7f && player->mGaugeTime > threshold * cap)
						player->mGaugeTime = threshold * cap;
				} else {
					player->mGaugeTarget = target;
					player->mGaugeTime   = 0;
				}
				if (player->mGaugeTime >= threshold) {
					XObj* hit = GetGameObjectByIndex(&gGame, player->mHitObjectIndex);
					if (actionMode == 1) {
						SetPlayerActionState(&player->mJump, 8);
						SetPlayerActionTarget(&player->mJump, hit);
					} else if (actionMode == 2) {
						SetPlayerActionState(&player->mJump, 11);
						SetPlayerActionTarget(&player->mJump, hit);
					} else if (actionMode == 3) {
						SetPlayerActionState(&player->mJump, 14);
						SetPlayerActionTarget(&player->mJump, hit);
					} else if (actionMode == 4) {
						if (IsPlayerCarryingPlug(player))
							ReleasePlayerLiftTarget(player);
						SetHangActionState(&player->mHang, 1);
						SetPlayerActionTarget(&player->mHang, hit);
					} else if (actionMode == 5) {
						if (IsPlayerCarryingPlug(player))
							ReleasePlayerLiftTarget(player);
						TryLeaveHang(&player->mHang);
						StopPlayerMotion(player);
					} else if (actionMode == 6) {
						if (IsPlayerCarryingPlug(player))
							ReleasePlayerLiftTarget(player);
						SetHangActionState(&player->mHang, 9);
						StopPlayerMotion(player);
					} else if (actionMode == 9) {
						if (IsPlayerCarryingPlug(player))
							ReleasePlayerLiftTarget(player);
						StopPlayerMotion(player);
						SetPushActionState(&player->mPush, 1);
						SetPlayerActionTarget(&player->mPush, hit);
						SetPushTargetState(&player->mPush, 0);
					}
					player->mGaugeTarget = NULL;
					player->mGaugeTime   = 0;
				}
			} else {
				player->mGaugeTarget = NULL;
				player->mGaugeTime   = 0;
			}
		} else {
			player->mGaugeTarget = NULL;
			player->mGaugeTime   = 0;
		}
	}
}

s32 gPlayerSuitIdleAnimations[9] = { 1, 0xCF7, 0xCF9, 0xCF8, 0xCFD, 1, 0xCFA, 0xCFB, 0xCFC };

static inline f32 GetStickMotion(CPadOne* pad)
{
	u8 blocked = (gGame.GetStatusFlags(0x20)) != 0;
	if (!blocked) {
		blocked = gGame.mEvt.mData.mScript != NULL;
	}
	if (blocked) {
		return 0.0f;
	}
	f32 x = pad->mStick.x;
	f32 y = pad->mStick.y;
	return nw4r::math::FSqrt(x * x + y * y);
}

static inline f32 PlayerGaitRate(f32 speed, bool slow)
{
	if (slow) {
		f32 rate = speed > 1.0f ? 1.0f : speed;
		if (rate < 0.5f)
			rate = 0.5f;
		return rate;
	} else {
		f32 rate = 0.5f * speed;
		if (rate > 1.0f)
			rate = 1.0f;
		if (rate < 0.7f)
			rate = 0.7f;
		return rate;
	}
}

static inline void ChangePlayerGait(XObjChr* p, s32 id, f32 rate)
{
	p->mFrameTime.mFrame = 4.0f + p->GetAnimFrame();
	if (p->mFrameTime.mFrame >= p->GetAnimEndFrame())
		p->mFrameTime.mFrame -= p->GetAnimEndFrame();
	p->SetAnim(id, FALSE, p->mFrameTime.mFrame, rate, 0.0f, 15.0f);
}

static inline void SetPlayerIdleAnim(XObjChr* p, s32 id)
{
	p->SetAnim(id, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
}

/**
 * @note Address: 0x800DCD40
 * @note Size: 0x11EC
 */
// NONMATCHING: gait, idle, fidget and action-specific animation selection are present;
// the ordered call set matches; switch layout, rate scheduling and register allocation still differ
void UpdatePlayerLocomotionAnimation(XObjChr* p, s32, CObj* model, u32, f32, f32)
{
	CPadOne* pad = &p->mPad;
	f32 motion   = GetStickMotion(pad);
	if (motion == 0.0f && p->mPreviousContactObject >= 0)
		motion = 0.8f;
	if (motion > 0.0f && (gGame.GetStatusFlags(0x100)) && !(gGame.GetStatusFlags(0x200)))
		motion = 0.0f;
	if (p->_1C9B8[2] > 0.0f)
		motion = 0.0f;
	if (__fpclassifyf(p->mWalkHeading) != FP_NAN)
		motion = PSVECMag(&p->mMoveSpeed0);

	// the gait goes by the speed he tries to go: divide out what the walk code scaled him by (obstacles or the rate multiplier)
	f32 speed;
	if (sBlockedObstacleCount >= 1) {
		f32 scale = 1.0f - 0.15f * (f32)sBlockedObstacleCount;
		if (scale < 0.7f)
			scale = 0.7f;
		speed = p->mMoveSpeed / scale;
	} else {
		speed
		    = p->mMoveSpeed / (((IsLiftActionState(&p->mLift, 4) && IsLiftTargetPlug(&p->mLift)) ? 1.135f : 1.0f) * (60.0f / gRefreshRate));
	}
	if ((p->mLift.mState == 0 || p->mLift.mState == 4) && !p->mHang.mState && !p->mJump.mState && !p->mLadder.mState && !p->mRope.mState
	    && !p->mPush.mState && !p->mTumble.mState && !p->mCopter.mState
	    && (p->mPopper.mState == 0 || p->mPopper.mState == 8 || p->mPopper.mState == 4) && !p->mRadar.mState) {
		f32 distance = PSVECDistance(&p->mMotion.mValue, &p->mMotion.mTarget);
		if (distance / (((IsLiftActionState(&p->mLift, 4) && IsLiftTargetPlug(&p->mLift)) ? 1.135f : 1.0f) * (60.0f / gRefreshRate))
		    >= 3.0f) {
			p->SetAnim(0x79, FALSE, 0.0f, 1.0f, 0.0f, 30.0f);
		} else if (p->GetAnimId() == 0x79 || p->GetAnimId() == 0x89 || p->GetAnimId() == 0xE0) {
			SetPlayerIdleAnim(p, 0x11);
			p->mIdleLoops = 3;
		}
	}
	if (p->mPopper.mState == 8 && p->mPopperObj.GetAnimId() == 5 && p->mPopperObj.GetAnimFrame() <= 15.0f) {
		if (gGame.mStage != 0xB || (p->GetAnimId() != 0x35 && p->GetAnimId() != 0x36)) {
			p->SetAnim(0x822, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		return;
	}
	if ((p->mLift.mState == 0 || p->mLift.mState == 4) && !p->mHang.mState && !p->mJump.mState && !p->mLadder.mState && !p->mRope.mState
	    && !p->mPush.mState && !p->mTumble.mState && !p->mCopter.mState
	    && (p->mPopper.mState == 0 || p->mPopper.mState == 8 || p->mPopper.mState == 4) && !p->mRadar.mState) {
		switch (p->GetAnimId()) {
		// standing and idle anims: moving starts the walk, standing still he may fidget
		case 0:
		case 1:
		case 2:
		case 8:
		case 0x11:
		case 0x12:
		case 0x4A:
		case 0xA1:
		case 0xA3:
		case 0x822:
		case 0x874:
		case 0x894:
		case 0x8B2:
		case 0xCF7:
		case 0xCF8:
		case 0xCF9:
		case 0xCFA:
		case 0xCFB:
		case 0xCFC:
		case 0xCFD:
		case 0x160:
		case 0x161:
		case 0x162:
		case 0x163: {
			BOOL script = gGame.mEvt.mData.mScript != NULL;
			if (script && __fpclassifyf(p->mWalkHeading) == FP_NAN
			    && (p->mCopterObj.mVisible || p->mPopperObj.mVisible || p->mRadarObj.mVisible || p->mOXObj.mVisible))
				break;
			if (motion != 0.0f) {
				SetPlayerIdleAnim(p, 3);
				p->mIdleLoops = 0;
				break;
			}
			if (p->_1C9B8[2] > 0.0f) {
				if (p->mLift.mState == 4) {
					if (IsCarryingToothbrush(&p->mLift) || IsCarryingSpoon(&p->mLift) || IsCarryingSquirter(&p->mLift))
						p->SetAnim(0x163, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
					else
						p->SetAnim(0x162, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				} else if (p->GetAttachment() == 2) {
					p->SetAnim(0x161, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				} else {
					p->SetAnim(0x160, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				}
				break;
			}
			// the shake is over: leave its anim for the plain idle
			if (p->GetAnimId() == 0x160 || p->GetAnimId() == 0x162 || p->GetAnimId() == 0x163 || p->GetAnimId() == 0x161) {
				SetPlayerIdleAnim(p, 0x11);
				p->mIdleLoops = rand() % 10 + 5;
				break;
			}
			if (p->mLift.mState != 0 || p->mFloorContactObjects[2] >= 0 || p->mSuits.mChangeStep)
				break;
			if (p->GetAttachment() == 1 || p->GetAttachment() == 3) {
				SetPlayerIdleAnim(p, 0x4A);
			} else if (p->GetAttachment() == 2) {
				SetPlayerIdleAnim(p, 0x822);
			} else if ((gGame.GetStatusFlags(0x100)) || script) {
				SetPlayerIdleAnim(p, 0x11);
				p->mIdleLoops = 3;
			} else if (model->IsAnimDone()) {
				if (p->mIdleLoops > 0)
					--p->mIdleLoops;
				if (p->mIdleLoops == 0 && (p->mPlayerStatus.mFlags & 4)) {
					s32 id = 0x11;
					if (!gGame.mEvt.mData.mScript && (p->mHitObjectIndex < 0 || p->mHitObjectIndex == p->mFloorContactObjects[0])) {
						// one time in four he fidgets, bits 4-5 of the same roll pick which
						s32 pick = rand();
						if (!(pick & 3)) {
							switch (pick & 0x30) {
							case 0x10:
								id = 1;
								break;
							case 0x20:
								id = 2;
								break;
							case 0x30:
								id = 0x12;
								break;
							default:
								id = gPlayerSuitIdleAnimations[p->mSuits.mCurrent];
								break;
							}
							p->mIdleLoops = rand() % 10 + 5;
						}
					}
					SetPlayerIdleAnim(p, id);
				}
			}
			break;
		}
		// walking, anim 3 and its variants (gPlayerAnimVariants)
		case 3:
		case 0xC:
		case 0x818:
		case 0x896:
			if (motion == 0.0f) {
				if (p->GetAttachment() == 1 || p->GetAttachment() == 3)
					SetPlayerIdleAnim(p, 0x4A);
				else {
					SetPlayerIdleAnim(p, 0x11);
					p->mIdleLoops = 3;
				}
			} else if (speed >= 1.25f) {
				ChangePlayerGait(p, 0x77, PlayerGaitRate(speed, false));
			} else {
				p->SetAnimRate(PlayerGaitRate(speed, true));
			}
			break;
		// jogging, anim 0x77 and its variants
		case 0x77:
		case 0x88:
		case 0x882:
		case 0x897:
			if (speed < 1.25f) {
				f32 rate = speed > 1.0f ? 1.0f : speed;
				if (rate < 0.5f)
					rate = 0.5f;
				ChangePlayerGait(p, 3, rate);
			} else if (speed >= 1.9f)
				ChangePlayerGait(p, 4, PlayerGaitRate(speed, false));
			else
				p->SetAnimRate(PlayerGaitRate(speed, false));
			break;
		// running, anim 4 and its variants
		case 4:
		case 0xD:
		case 0x819:
		case 0x898:
			if (speed < 1.25f) {
				f32 rate = speed > 1.0f ? 1.0f : speed;
				if (rate < 0.5f)
					rate = 0.5f;
				ChangePlayerGait(p, 3, rate);
			} else if (speed < 1.9f) {
				f32 rate = speed > 1.0f ? 1.0f : speed;
				if (rate < 0.5f)
					rate = 0.5f;
				ChangePlayerGait(p, 0x77, rate);
			} else
				p->SetAnimRate(PlayerGaitRate(speed, false));
			break;
		}
	}
}

// the eyelids: in the anims that allow it he blinks after a random wait, stepping the lids two frames at a time
void fn_800DDF2C(XObjChr* chr, s32 frames)
{
	if (chr->mBlinkAnims[chr->GetAnimId() % 1000]) {
		if (chr->mBlinkWait > 0) {
			if ((chr->mBlinkWait -= frames) < 0)
				chr->mBlinkWait = 0;
		}
		if (chr->mBlinkWait == 0) {
			if (chr->mBlinkFrame < 0)
				chr->mBlinkFrame = 0;
			else
				chr->mBlinkFrame += 2;
			if (chr->mBlinkFrame > 10) {
				s32 wait         = 0.5f * gRefreshRate + rand() % gRefreshRate;
				chr->mBlinkFrame = -1;
				chr->mBlinkWait  = wait;
			}
		}
	} else {
		s32 wait         = 0.5f * gRefreshRate + rand() % gRefreshRate;
		chr->mBlinkFrame = -1;
		chr->mBlinkWait  = wait;
	}
}

static inline bool IsActionIdleOr(const XAction& action, s32 rest)
{
	s32 state = action.mState;
	return state == 0 || state == rest;
}

static inline bool IsActiveActionTarget(const XAction& action, const XObj* object)
{
	return action.mState != 0 && action.mTarget == object;
}

// NONMATCHING: retail allocates the current object to r30 and its priority to r29, the build uses r25/r30;
// the idle-action tests also use the complementary branch shape
void UpdatePlayerLookAtObjects(XObjChr* player, u32 frames)
{
	BOOL enabled;
	if (gGame.mEvt.mData.mScript != NULL || gGame.GetStatusFlags(0x100) || player->mPreviousContactObject >= 0)
		enabled = FALSE;
	else if (player->GetAttachment() == 1 || player->GetAttachment() == 2 || player->GetAttachment() == 3)
		enabled = FALSE;
	else if (IsActionIdleOr(player->mLift, 4) && IsActionIdleOr(player->mHang, 5) && player->mJump.mState == 0
	         && IsActionIdleOr(player->mLadder, 5) && IsActionIdleOr(player->mRope, 5) && player->mPush.mState == 0
	         && player->mTumble.mState == 0 && player->mCopter.mState == 0 && player->mPopper.mState == 0 && player->mRadar.mState == 0)
		enabled = TRUE;
	else
		enabled = FALSE;

	CVec pos(*player->GetPos());
	CVec head  = player->GetJointWorldPos("head_chn");
	XObj* best = NULL;
	if (enabled) {
		f32 nearest      = NAN;
		s16 bestPriority = 0;
		for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
			XObj* object = gGame.mXObjs.mObjects[i];
			if (!(object->mStatus.mFlags & 1) || !(object->mStatus.mFlags & 0x10000) || (object->mStatus.mFlags & 0x4000000000000000ULL)
			    || object == player || object->GetKind() >= 10000)
				continue;
			if (IsActiveActionTarget(player->mLift, object) || IsActiveActionTarget(player->mHang, object)
			    || IsActiveActionTarget(player->mJump, object) || IsActiveActionTarget(player->mLadder, object)
			    || IsActiveActionTarget(player->mRope, object) || IsActiveActionTarget(player->mPush, object)
			    || IsActiveActionTarget(player->mTumble, object) || IsActiveActionTarget(player->mCopter, object)
			    || IsActiveActionTarget(player->mPopper, object) || IsActiveActionTarget(player->mRadar, object))
				continue;
			s16 priority = object->GetLookPriority();
			if (priority == 0)
				continue;
			CVec target(*object->GetPos());
			if (target.y > pos.y - 4.0f && target.y < 4.0f + head.y) {
				f32 dx       = pos.x - target.x;
				f32 dz       = pos.z - target.z;
				f32 distance = nw4r::math::FSqrt(dx * dx + dz * dz);
				if (distance < object->GetLookRange()) {
					f32 yaw = WrapAngle((f32)atan2(target.x - pos.x, target.z - pos.z) - player->mMoveRotate.y);
					if (yaw <= HALF_PI || yaw >= 3.0f * HALF_PI) {
						BOOL select = FALSE;
						if (best == NULL)
							select = TRUE;
						else if (priority > bestPriority)
							select = TRUE;
						else if (priority >= bestPriority && distance < nearest)
							select = TRUE;
						if (select) {
							nearest      = distance;
							best         = object;
							bestPriority = priority;
						}
					}
				}
			}
		}
	}

	if (best != NULL) {
		player->mEyeAimRecord.mSnap[0] = player->mEyeAimRecord.mSnap[1] = 1;
		player->mEyeAimRecord.mTargetObject                             = best;
		player->mEyeAimRecord.mTarget.x                                 = NAN;
		player->mEyeAimRecord.mCamera                                   = NULL;
		player->mEyeAimRecord.mPitch                                    = NAN;
		player->mEyeAimRecord.mYaw                                      = NAN;
	} else {
		BOOL update = FALSE;
		if (player->mEyeAimRecord.mSnap[0] == 0 && player->mEyeAimRecord.mSnap[1] == 0)
			update = TRUE;
		if (!update) {
			player->mEyeAimRecord.mSnap[0] = player->mEyeAimRecord.mSnap[1] = 2;
			player->mEyeAimRecord.mTargetObject                             = NULL;
			player->mEyeAimRecord.mTarget.x                                 = NAN;
			player->mEyeAimRecord.mCamera                                   = NULL;
			player->mEyeAimRecord.mPitch                                    = NAN;
			player->mEyeAimRecord.mYaw                                      = NAN;
			player->mEyeAimRecord.m_30                                      = 0.0f;
			player->mEyeAimRecord.m_2C                                      = 0.0f;
			player->mEyeAimRecord.mRotation.mTarget.Set(0.0f, 0.0f, 0.0f);
		}
	}
	BOOL update = FALSE;
	if (player->mEyeAimRecord.mSnap[0] == 0 && player->mEyeAimRecord.mSnap[1] == 0)
		update = TRUE;
	if (!update)
		fn_800C6CF0(&player->mEyeAimRecord, frames);
}

void UpdatePlayerActionAnimations(XObjChr* player, u32 frames)
{
	if (!(player->mPlayerStatus.mFlags & 0x80000000)) {
		s32 anim  = player->GetAnimId();
		f32 frame = player->GetAnimFrame();
		f32 end   = player->GetAnimEndFrame();
		UpdateLiftActionAnimation(&player->mLift, anim, player, frames, frame, end);
		UpdatePlayerHangAction(&player->mHang, anim, player, frames, frame, end);
		UpdatePlayerJumpAction(&player->mJump, anim, player, frames, frame, end);
		UpdateLadderActionAnimation(&player->mLadder, anim, player, frames, frame, end);
		UpdatePlayerRopeAction(&player->mRope, anim, player, frames, frame, end);
		UpdatePushActionAnimation(&player->mPush, anim, player, frames, frame, end);
		UpdatePlayerTumbleAnimation(&player->mTumble, anim, player, frames, frame, end);
		UpdatePlayerCopterFlight(&player->mCopter, anim, player, frames, frame, end);
		UpdatePlayerPopperAction(&player->mPopper, anim, player, frames, frame, end);
		UpdateRadarTargeting(&player->mRadar, anim, player, frames, frame, end);
		if (player->mAttachmentRequest < 0 && !gGame.GetStatusFlags(0x400)) {
			UpdatePlayerLocomotionAnimation(player, anim, NULL, frames, frame, end);
		}
		switch (anim) {
		case 0x5D:
			if (player->IsAnimDone()) {
				player->SetAnim(0x5E, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			}
			break;
		case 0x5F:
			if (player->IsAnimDone()) {
				player->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				player->mIdleLoops = 3;
			}
			break;
		case 0x78:
		case 0x13B:
		case 0xEF:
			if (player->IsAnimDone()) {
				player->SetAnim(0x11, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				player->mIdleLoops = 3;
			}
			break;
		}
	}
	fn_800DDF2C(player, frames);
	UpdatePlayerLookAtObjects(player, frames);
	BOOL skipHeadAim = FALSE;
	if (player->mHeadAimRecord.mSnap[0] == 0 && player->mHeadAimRecord.mSnap[1] == 0) {
		skipHeadAim = TRUE;
	}
	if (!skipHeadAim) {
		fn_800C6CF0(&player->mHeadAimRecord, frames);
	}
	if (player->mFlashTimer > 0) {
		if ((player->mFlashTimer -= frames) < 0) {
			player->mFlashTimer = 0;
		}
		player->mFlashCount++;
		if (player->mFlashTimer > 0) {
			f32 flash = (f32)player->mFlashTimer / gRefreshRate;
			player->SetColor(1, 128.0f * flash, 0, 0, 0.0f);
			StartScreenFade(&gGame.mScrnTex.mColor, 128.0f * flash, 0, 0, 0, 128.0f * flash, 0, 0, 0, 0.0f);
		} else {
			player->SetColor(1, 0, 0, 0, 0.0f);
			StartScreenFade(&gGame.mScrnTex.mColor, 0, 0, 0, 0, 100, 100, 200, 0, 0.0f);
		}
	}
}

// NONMATCHING: Wii action costs, battery depletion, the HUD's drain mark, effect cleanup and warning fades
// are present; switch layout and register scheduling differ
void UpdatePlayerBattery(XObjChr* p, u32 frames)
{
	const CPadOne* pad = &p->mPad;
	// the row of the action battery costs (GetPlayerActionParameter) for what he does: 0-1 standing, 2 walk, 3 jog, 4 run; -1 none
	s32 index = -1;
	if (p->mLift.mState && p->mJump.IsState(0)) {
		switch (p->mLift.mState) {
		case 1:
		case 2:
		case 21:
			index = 7;
			break;
		case 6:
		case 20:
			index = 8;
			break;
		case 3:
		case 4:
		case 29:
		case 30:
			if (p->mJump.IsState(0)) {
				switch (p->GetAnimId()) {
				case 0x89:
				case 0xE0:
					index = 5;
					break;
				case 0x896:
				case 0xC:
					index = 2;
					break;
				case 0x897:
				case 0x88:
					index = 3;
					break;
				case 0x898:
				case 0xD:
					index = 4;
					break;
				case 0x895:
					index = 34;
					break;
				case 0x8B7:
				case 0x8AF:
				case 0x157:
					index = 35;
					break;
				case 0x8B1:
					index = 36;
					break;
				default:
					index = 0;
					break;
				}
			}
			break;
		case 28: // using the toothbrush
		case 31:
			switch (p->GetAnimId()) {
			case 0x895:
				index = 34;
				break;
			case 0x152:
				index = 4;
				break;
			}
			break;
		case 32: // the spoon
		case 33:
			switch (p->GetAnimId()) {
			case 0x8AF:
			case 0x157:
				index = 35;
				break;
			case 0x8B7:
				index = 4;
				break;
			case 0x156:
				index = 0;
				break;
			}
			break;
		case 34: // the mug
		case 35:
			if (p->GetAnimId() == 0x8B1)
				index = 36;
			break;
		case 38: // the squirter
		case 39:
			switch (p->GetAnimId()) {
			case 0x8C0:
			case 0x8C1:
				index = 37;
				break;
			case 0x8C2:
			case 0x8C3:
			case 0x8C4:
			case 0x8C5:
				index = 38;
				break;
			}
			break;
		case 14:
			index = 9;
			break;
		}
	} else if (p->mHang.mState) {
		switch (p->mHang.mState) {
		case 1:
		case 2:
			index = 10;
			break;
		case 4:
			index = 14;
			break;
		case 5:
			if (p->mHang.mMoveDirection == -1 || p->mHang.mMoveDirection == 1)
				index = 11;
			else
				index = 0;
			break;
		case 6:
		case 7:
			index = 12;
			break;
		case 9:
			index = 13;
			break;
		}
	} else if (p->mJump.mState) {
		switch (p->mJump.mState) {
		case 8:
		case 9:
		case 11:
		case 12:
		case 14:
		case 15:
			index = 15;
			break;
		case 6:
			index = 16;
			break;
		}
	} else if (p->mLadder.mState) {
		switch (p->mLadder.mState) {
		case 1:
		case 2:
			index = 17;
			break;
		case 5:
			if (p->mLadder.mMoveDirection == 1)
				index = 18;
			else if (p->mLadder.mMoveDirection == -1)
				index = 19;
			else
				index = 0;
			break;
		case 6:
			index = 20;
			break;
		case 7:
		case 9:
			index = 21;
			break;
		}
	} else if (p->mRope.mState) {
		switch (p->mRope.mState) {
		case 1:
		case 2:
			index = 22;
			break;
		case 5:
			if (p->mRope.mMoveDirection == 1 || p->mRope.mMoveDirection == 2)
				index = 23;
			else if (p->mRope.mMoveDirection == -1)
				index = 24;
			else
				index = 0;
			break;
		case 6:
			index = 25;
			break;
		case 8:
			index = 26;
			break;
		}
	} else if (p->mPush.mState) {
		switch (p->mPush.mState) {
		case 2:
			if (p->mPush.mMoveDirection == 1 || p->mPush.mMoveDirection == -1)
				index = 27;
			else
				index = 0;
			break;
		}
	} else if (p->mCopter.mState) {
		switch (p->mCopter.mState) {
		case 1:
		case 2:
			index = 6;
			break;
		case 3:
			index = 28;
			break;
		case 4:
			index = 29;
			break;
		}
	} else {
		if (p->mPopper.mState != 0 && p->mPopper.mState != 4) {
			switch (p->mPopper.mState) {
			case 1:
			case 2:
			case 9:
			case 10:
				index = 6;
				break;
			case 3:
				index = 0;
				break;
			case 6:
			case 7:
			case 8:
				if (p->mPopper.mShotStrength)
					index = 30;
				break;
			default:
				break;
			}
		} else if (p->mRadar.mState != 0) {
			switch (p->mRadar.mState) {
			case 1:
			case 2:
				index = 6;
				break;
			case 3:
			case 4:
			case 5:
				index = 32;
				break;
			default:
				if (p->mRadar.mTarget)
					index = 33;
				break;
			}
		} else if (p->mRadar.mTarget) {
			index = 33;
		} else {
			switch (p->GetAnimId()) {
			case 0x79:
				index = 5;
				break;
			case 3:
			case 0xA3:
			case 0x818:
			case 0x874:
				index = 2;
				break;
			case 0x77:
			case 0x882:
				index = 3;
				break;
			case 4:
			case 0x819:
				index = 4;
				break;
			case 1:
			case 0x11:
			case 0x4A:
			case 0xA1:
			case 0x822:
				index = 0;
				break;
			case 2:
			case 0x12:
			case 0xCF7:
			case 0xCF8:
			case 0xCF9:
			case 0xCFA:
			case 0xCFB:
			case 0xCFC:
			case 0xCFD:
				index = 1;
				break;
			}
		}
	}
	// battery per second, the table holds hundredths; row 9 instead drains about the lift's mBatteryCost each update
	f32 drain = 0.0f;
	if (index >= 0) {
		if (index == 9) {
			f32 rate = (u32)gRefreshRate / frames;
			drain    = rate * p->mLift.mBatteryCost;
		} else
			drain = GetPlayerActionParameter(index) / 100.0f;
	}
	if ((s32)p->mParams._1C[0] > 0) { // unlimited battery, script commands 850/851
		drain = 0.0f;
		p->mParams.SetBattery(p->mParams.mMaxBattery);
	} else if (p->mPlug.mConnection > 0 && (u8)p->mPlug.mConnection) {
		drain = 0.0f;
		p->mParams.SetBattery(p->mParams.mMaxBattery);
	} else if (gGame.mEvt.mData.mScript || (gGame.GetStatusFlags(0xC00))) {
		drain = 0.0f;
	} else if ((gGame.GetStatusFlags(0x80000000)) && !(gGame.GetStatusFlags(0x120)) && pad->mSubStick.y != 0.0f) {
		drain = 0.0f;
	}
	// the InfoScrn's _1E4.x takes the drain (3 early in anim 0x151, at most 20) once _1E4.y has reached it
	Vec& gauge = gGame.mInfoScrn._1E4;
	if (p->GetAnimId() == 0x151 && p->GetAnimFrame() < 60.0f) {
		if (gauge.y >= gauge.x)
			gauge.x = 3.0f;
	} else if (drain > 20.0f) {
		if (gauge.y >= gauge.x)
			gauge.x = 20.0f;
	} else if (gauge.y >= gauge.x)
		gauge.x = drain;
	if (drain > 0.0f)
		drain /= (f32)gRefreshRate;
	// mIdleTimer runs down while he stands or idles in place, else resets to a second; at 0 the HUD slides its counters in
	s32 anim = p->GetAnimId();
	if (!gGame.mEvt.mData.mScript
	    && (p->mAttachmentRequest >= 0 || anim == 0x11 || anim == 1 || anim == 2 || anim == 0x12 || anim == 0xCF7 || anim == 0xCF8
	        || anim == 0xCF9 || anim == 0xCFA || anim == 0xCFB || anim == 0xCFC || anim == 0xCFD || anim == 0xB || anim == 0xA || anim == 9
	        || anim == 5 || anim == 0x158 || anim == 6 || anim == 0x159 || anim == 7 || anim == 8 || anim == 0x894 || anim == 0x895
	        || anim == 0x8AE || anim == 0x8AF || anim == 0x8B1 || anim == 0x8B2 || anim == 0x8B3 || anim == 0x14 || anim == 0x67
	        || anim == 0x68 || anim == 0x8A || anim == 0x8C || anim == 0x3F || anim == 0x4A || anim == 0xA1 || anim == 0x822
	        || (anim >= 0x5D && anim <= 0x5F))) {
		if (p->mIdleTimer > 0.0f) {
			if ((p->mIdleTimer -= (f32)frames) < 0.0f)
				p->mIdleTimer = 0.0f;
		}
	} else {
		p->mIdleTimer = (f32)gRefreshRate;
	}
	if (p->mBatteryDrains) {
		f32 battery;
		if ((p->mTumble.mState == 8 || p->mTumble.mState == 9) && p->mHitStrength > 0.0f) {
			battery         = p->mParams.mBattery - p->mHitStrength;
			p->mHitStrength = 0.0f;
		} else {
			battery = p->mParams.mBattery - drain * (f32)frames;
		}
		if (battery < 0.0f)
			battery = 0.0f;
		if (battery != p->mParams.mBattery)
			p->mParams.SetBattery(battery);
		// the battery ran out: he collapses (tumble 4), the camera turns to him and the sounds of what he was doing stop
		if (IsStopped(p) && !gGame.mEvt.mData.mScript && gGame.GetStatusFlags(0x40000000) && GetStageBatteryDepletedScript()
		    && p->mAttachmentRequest < 0
		    && (p->mLift.mState == 0 || p->mLift.mState == 4 || p->mLift.mState == 29 || p->mLift.mState == 33 || p->mLift.mState == 35
		        || (p->mLift.mState == 2 && p->GetAnimId() == 0x159))
		    && p->mCopter.mState == 0 && p->mTumble.mState != 4) {
			ResetPlayerAttachment(p, -1);
			p->mTumble.mState = 4;
			p->SetColor(1, 255, 0, 0, 0.0f);
			p->SetColor(1, 0, 0, 0, 0.4f);
			StartScreenFade(&gGame.mScrnTex.mColor, 255, 0, 0, 0, 100, 100, 200, 0, 0.4f);
			p->mPlug.mConnection = 0;
			gGame.mMotionControlCamera.EndEye();
			SetAreaCameraInterestTarget((CCameraActionArea*)gGame.mCameraActions.mTable[1], 4, p, 0.5f);
			SelectActiveAreaCameraEntryByViewDirection((CCameraActionArea*)gGame.mCameraActions.mTable[1], 1, 1.0f);
			gGame.mSubwin.mEnabled = 0;
			fn_800A12F8((EffectInstance*)&gGame.mEvtPtcl, 0x1D, FALSE);
			if (IsWiiSfxPlaying(&gGame.mSound, 0x75))
				StopWiiSfx(&gGame.mSound, 0x75, 0.0f);
			if (IsWiiSfxPlaying(&gGame.mSound, 499))
				StopWiiSfx(&gGame.mSound, 499, 0.0f);
			if (IsWiiSfxPlaying(&gGame.mSound, 0x1F8))
				StopWiiSfx(&gGame.mSound, 0x1F8, 0.0f);
			if (IsWiiSfxPlaying(&gGame.mSound, 0x1F9))
				StopWiiSfx(&gGame.mSound, 0x1F9, 0.0f);
			if (IsWiiSfxPlaying(&gGame.mSound, 0x1FA))
				StopWiiSfx(&gGame.mSound, 0x1FA, 0.0f);
			if (IsWiiSfxPlaying(&gGame.mSound, 0x1FB))
				StopWiiSfx(&gGame.mSound, 0x1FB, 0.0f);
		}
	}
	if (p->mParams.mBattery > 0.0f && p->mParams.mBattery <= 30.0f) {
		p->mBatteryWarningFrames += frames;
		if (p->mAnmQueue.mColorStep[1].mSpeed.x == 0.0f && p->mAnmQueue.mColorStep[1].mSpeed.y == 0.0f
		    && p->mAnmQueue.mColorStep[1].mSpeed.z == 0.0f && p->mBatteryWarningFrames >= gRefreshRate && !gGame.mEvt.mData.mScript) {
			p->SetColor(1, 255, 100, 0, 0.0f);
			p->SetColor(1, 0, 0, 0, 1.0f);
			StartScreenFade(&gGame.mScrnTex.mColor, 255, 100, 0, 0, 100, 100, 200, 0, 1.0f);
			p->mBatteryWarningFrames = 0;
			p->mBatteryWarningFade   = 1.0f;
			StopWiiSfx(&gGame.mSound, 0x11E, 0.0f);
			PlayWiiSoundEffect(&gGame.mSound, 0x11E, 1.0f, 0.0f);
		}
	} else if (p->mBatteryWarningFrames > 0) {
		p->mBatteryWarningFrames = 0;
		p->mBatteryWarningFade   = 0.0f;
	}
	if (p->mBatteryWarningFade > 0.0f) {
		if ((p->mBatteryWarningFade -= 0.02f * (f32)frames) < 0.0f)
			p->mBatteryWarningFade = 0.0f;
		p->mBatteryWarningAngle -= DEG2RAD * 5.0f * (f32)frames;
	}
	if ((p->mParams.mBattery <= 0.0f || p->mParams.mBattery > 30.0f
	     || (gGame.mEvt.mData.mScript != NULL && gGame.mEvt.mData.mScript != GetStageZButtonScript()))
	    && IsWiiSfxPlaying(&gGame.mSound, 0x11E)) {
		StopWiiSfx(&gGame.mSound, 0x11E, 0.0f);
	}
}

// fires on the frame it crosses mStart
s32 FrameSoundOnStartFrame(XObj* object, FrameEventTime* time, const FrameEvent* event)
{
	if ((time->mLastFrame < event->mStart || time->mLastFrame > time->mFrame) && time->mFrame >= event->mStart)
		return 1;
	return 0;
}

// fires on the frame it crosses mStart or mEnd, a loop back counts as crossing
s32 FrameSoundOnEitherBoundary(XObj* object, FrameEventTime* time, const FrameEvent* event)
{
	if (((time->mLastFrame < event->mStart || time->mLastFrame > time->mFrame) && time->mFrame >= event->mStart)
	    || ((time->mLastFrame < event->mEnd || time->mLastFrame > time->mFrame) && time->mFrame >= event->mEnd))
		return 1;
	return 0;
}

// keep the sound playing until the anim ends
s32 FrameSoundUntilAnimEnd(XObj* object, FrameEventTime* time, const FrameEvent* event)
{
	if (object->IsAnimDone()) {
		if (IsWiiSfxPlaying(&gGame.mSound, event->mId))
			return -1;
	} else {
		if (!IsWiiSfxPlaying(&gGame.mSound, event->mId))
			return 1;
	}
	return 0;
}

// keep the sound playing inside the window only
s32 FrameSoundInFrameWindow(XObj* object, FrameEventTime* time, const FrameEvent* event)
{
	if (time->mFrame >= event->mStart && time->mFrame < event->mEnd) {
		if (!IsWiiSfxPlaying(&gGame.mSound, event->mId))
			return 1;
	} else {
		if (IsWiiSfxPlaying(&gGame.mSound, event->mId))
			return -1;
	}
	return 0;
}

// start while the sound isn't playing
s32 FrameSoundStartIfSilent(XObj* object, FrameEventTime* time, const FrameEvent* event)
{
	return IsWiiSfxPlaying(&gGame.mSound, event->mId) ? FALSE : TRUE;
}

// stop once the sound is playing
s32 FrameSoundStopIfPlaying(XObj* object, FrameEventTime* time, const FrameEvent* event)
{
	return IsWiiSfxPlaying(&gGame.mSound, event->mId) ? -1 : 0;
}

static inline s32 ActionTargetPlacement(const XAction& action)
{
	if (action.mTarget != NULL) {
		StagePlacement* placement = action.mTarget->mCoord.mPlacement;
		return GetStagePlacementIndex(placement);
	}
	return -1;
}

// NONMATCHING: retail keeps the player in r16 and the contact indices in r19-r22; the build shifts those
// register roles, while the format calls, arguments and placement calculations match
void XObjChr::DrawDebugStatus()
{
	XObjChr* player = this;
	CVec* position  = player->GetPos();
	s32 nearIndex   = player->mPreviousContactObject;
	s32 hitIndex    = player->mHitObjectIndex;
	s32 rideIndex   = player->mFloorContactObjects[0];
	s32 eventIndex  = player->mFloorContactObjects[2];
	s32 lift        = ActionTargetPlacement(player->mLift);
	s32 hang        = ActionTargetPlacement(player->mHang);
	s32 jump        = ActionTargetPlacement(player->mJump);
	s32 ladder      = ActionTargetPlacement(player->mLadder);
	s32 rope        = ActionTargetPlacement(player->mRope);
	s32 push        = ActionTargetPlacement(player->mPush);
	f32 floorHeight = NAN;
	u32 flags       = 0;
	s32 floor       = -1;
	if (eventIndex >= 0) {
		flags = (gGame.mXObjs.mObjects[eventIndex]->mStatus.mFlags & 0xFF00000000ULL) >> 32;
	} else if (hitIndex >= 0) {
		XObj* object = gGame.mXObjs.mObjects[hitIndex];
		floorHeight  = object->mSelectedFloorHeight - player->mMoveTranslate.y;
		floor        = object->mSelectedFloorIndex;
		flags        = (object->mStatus.mFlags & 0xFF00000000ULL) >> 32;
	}
	f32 endFrame = player->GetAnimEndFrame();
	s32 anim     = player->GetAnimId();
	DrawGsStrokeTextFormat(&gGame.mGs, -1,
	                       "\\B000000B0POS(%6.2f,%6.2f,%6.2f) %3d %6.3f %6.3f\n%3d(%6.2f/%6.2f), %d\n\n"
	                       "NEAR:%3d(%6.2f)\nHIT :%3d(%02X)\n    :%3d(%.2f)\nRIDE:%3d\nEVT :%3d\n",
	                       (f32)gScreenSafeLeft, (f32)gScreenSafeTop, 0.0f, 11.0f, 12.0f, position->x, position->y, position->z,
	                       (s32)(RAD2DEG * player->mMoveRotate.y), player->mMoveSpeed, player->mMoveSpeed0.y, anim,
	                       player->mFrameTime.mFrame, endFrame, player->mIdleLoops, nearIndex, player->mNearDistance, hitIndex, flags,
	                       floor, floorHeight, rideIndex, eventIndex);
	DrawGsStrokeTextFormat(&gGame.mGs, -1,
	                       "\\B000000B0ACT :%2d\nLIFT:%2d(%d)\nHANG:%2d(%d)\nJUMP:%2d(%d)\nLADR:%2d(%d)\n"
	                       "ROPE:%2d(%d)\nPUSH:%2d(%d)\nTMBL:%2d\nCOPT:%2d\nPOPP:%2d\nRADR:%2d\n",
	                       (f32)gScreenSafeLeft, (f32)(gScreenSafeTop + 108), 0.0f, 11.0f, 12.0f, player->mAttachment, player->mLift.mState,
	                       lift, player->mHang.mState, hang, player->mJump.mState, jump, player->mLadder.mState, ladder,
	                       player->mRope.mState, rope, player->mPush.mState, push, player->mTumble.mState, player->mCopter.mState,
	                       player->mPopper.mState, player->mRadar.mState);
}

// the anim rate at the game's frame rate, 1.135 times faster in lift state 4 except for anim 0x13B
// NONMATCHING: retail reads mLift.mState ahead of the prologue's stores
f32 fn_800E32B8(XObjChr* chr, s32 anim)
{
	f32 rate;
	if (chr->mLift.mState == 4 && IsLiftTargetPlug(&chr->mLift) && anim != 0x13B) {
		rate = 1.135f;
	} else {
		rate = 1.0f;
	}
	return rate * (60.0f / gRefreshRate);
}

// sets every anim of a model to frame
static inline void SetModelFrame(XObj* object, f32 frame)
{
	for (int i = 0; i < 6; i++) {
		nw4r::g3d::AnmObj* anm = object->mObject.m_pScnMdl->GetAnmObj((nw4r::g3d::ScnMdlSimple::AnmObjType)i);
		if (anm != NULL) {
			anm->SetFrame(frame);
		}
	}
}

// the anim rate scale of fn_800E32B8 shared with fn_800E3968
static inline f32 PlayerAnimRateScale(XObjChr* chr, s32 anim)
{
	f32 rate;
	if (chr->mLift.mState == 4 && IsLiftTargetPlug(&chr->mLift) && anim != 0x13B) {
		rate = 1.135f;
	} else {
		rate = 1.0f;
	}
	return rate * (60.0f / gRefreshRate);
}

// NONMATCHING: variant selection, suit parts, plug rate and the call set match;
// temporary lifetime and register allocation still differ
static inline void FindPlayerAnimVariant(s32& id, s32 variant)
{
	for (s32 i = 0; gPlayerAnimVariants[i].normal >= 0; ++i) {
		if (gPlayerAnimVariants[i].normal != id)
			continue;
		if (variant == 0 && gPlayerAnimVariants[i].carrying >= 0)
			id = gPlayerAnimVariants[i].carrying;
		else if (variant == 2) {
			if (gPlayerAnimVariants[i].attachment >= 0)
				id = gPlayerAnimVariants[i].attachment;
		} else if (gPlayerAnimVariants[i].lifted >= 0)
			id = gPlayerAnimVariants[i].lifted;
		break;
	}
}

static inline f32 PlayerAnimRateMultiplier(XObjChr* chr, s32 anim)
{
	if (chr->mLift.mState == 4 && IsLiftTargetPlug(&chr->mLift) && anim != 0x13B) {
		return 1.135f;
	}
	return 1.0f;
}

// anims from 3000 up are the suit's, from 2000 up the attachment's, as on the GameCube
static inline s32 SuitAnimGroup(XObjChr* chr, s32 id)
{
	bool ret = false;
	if (id >= 3000 && chr->mSuitAnim.mAnm.m_pScnMdl != NULL) {
		ret = true;
	}
	return ret ? id / 3000 : 0;
}

static inline s32 AtcAnimGroup(XObjChr* chr, s32 id)
{
	bool ret = false;
	if (id >= 2000 && chr->mAttachmentAnim.mAnm.m_pScnMdl != NULL) {
		ret = true;
	}
	return ret ? id / 2000 : 0;
}

void XObjChr::SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate)
{
	if (_969C != 0) {
		blend = 1.0f;
		_969C = 0;
	}
	if (IsCarryingToothbrush(&mLift) || IsCarryingSpoon(&mLift) || IsCarryingSquirter(&mLift))
		FindPlayerAnimVariant(id, 0);
	else if (mLift.mState == 4)
		FindPlayerAnimVariant(id, 1);
	else if (mLift.mState == 0 && (GetAttachment() == 1 || GetAttachment() == 3))
		FindPlayerAnimVariant(id, 2);
	if (SuitAnimGroup(this, id) == 1) {
		XObj::SetAnim(id, force, frame, rate * PlayerAnimRateMultiplier(this, id), blend, blendRate);
	} else if (AtcAnimGroup(this, id) == 1) {
		XObj::SetAnim(id, force, frame, rate * PlayerAnimRateMultiplier(this, id), blend, blendRate);
	} else {
		XObj::SetAnim(id, force, frame, rate * PlayerAnimRateMultiplier(this, id), blend, blendRate);
	}
	XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
	// the flag word itself against TRUE (xori 1 at 0x800E36F4), as fn_800E3968 below
	if ((suit->mStatus.mFlags & 1) == TRUE) {
		suit->SetAnim(id, force, frame, rate * PlayerAnimRateMultiplier(this, id), blend, blendRate);
		if (mSuits.mCurrent == 6) {
			switch (id) {
			case 0xCE8:
				if (mSuits.mParts[mSuits.mCurrent].GetAnimId() != 1)
					mSuits.mParts[mSuits.mCurrent].SetAnim(1, force, frame, rate * PlayerAnimRateMultiplier(this, id), blend, blendRate);
				break;
			case 0xCE7:
				if (mSuits.mParts[mSuits.mCurrent].GetAnimId() != 2)
					mSuits.mParts[mSuits.mCurrent].SetAnim(2, force, frame, rate * PlayerAnimRateMultiplier(this, id), blend, blendRate);
				break;
			default:
				if (mSuits.mParts[mSuits.mCurrent].GetAnimId() != 0)
					mSuits.mParts[mSuits.mCurrent].SetAnim(0, force, frame, rate * PlayerAnimRateMultiplier(this, id), blend, blendRate);
				break;
			}
		}
	}
}

// scales his own anim rate and the worn suit's by frame
void fn_800E3968(XObjChr* chr, f32 frame)
{
	chr->CObj::SetAnimRate(frame * PlayerAnimRateScale(chr, chr->GetAnimId()));
	if ((chr->mSuits.mObjects[chr->mSuits.mCurrent].mStatus.mFlags & 1) == TRUE) {
		chr->mSuits.mObjects[chr->mSuits.mCurrent].SetAnimRate(frame * PlayerAnimRateScale(chr, chr->GetAnimId()));
	}
}

// his anims and the worn suit's to frame
void fn_800E3AE4(XObjChr* chr, f32 frame)
{
	SetModelFrame(chr, frame);
	if ((chr->mSuits.mObjects[chr->mSuits.mCurrent].mStatus.mFlags & 1) == TRUE) {
		SetModelFrame(&chr->mSuits.mObjects[chr->mSuits.mCurrent], frame);
	}
}

// stores the flag, hides his head nodes and has the worn suit do the same
void XObjChr::vf28C(BOOL hide)
{
	m_9C8 = hide != 0;
	fn_800F3E9C(this, hide != 0);
	XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
	if ((suit->mStatus.mFlags & 1) == TRUE) {
		suit->vf28C(hide);
	}
}

// the same for his left-arm nodes
void XObjChr::vf290(BOOL hide)
{
	m_9C9 = hide != 0;
	fn_800F403C(this, hide != 0);
	XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
	if ((suit->mStatus.mFlags & 1) == TRUE) {
		suit->vf290(hide);
	}
}

// NONMATCHING: all animation target cases and the target history are present;
// aggregate return homes and float/register scheduling remain different
Vec XObjChr::GetCameraTarget()
{
	if ((mStatus.mFlags & 1)) {
		s32 anim = GetAnimId();
		Vec target;
		if (anim == 0xaf || anim == 0xea) {
			CVec joint = GetJointWorldPos("second_null");
			CVec start = *GetPos();
			f32 end    = GetAnimEndFrame();
			f32 t      = GetAnimFrame() / end;
			if (t > 1.0f)
				t = 1.0f;
			target = start + (joint - start) * t + (Vec) { 0, 10, 0 };
		} else if (anim == 0x17 || anim == 0x7d || anim == 0x1f || anim == 0x20) {
			CVec joint = GetJointWorldPos("second_null");
			CVec start = *GetPos();
			start.x    = joint.x;
			start.z    = joint.z;
			f32 end    = GetAnimEndFrame();
			f32 t      = GetAnimFrame() / end;
			if (t > 1.0f)
				t = 1.0f;
			target = start + (joint - start) * t + (Vec) { 0, 10, 0 };
		} else if (anim == 0x76) {
			CVec joint = GetJointWorldPos("second_null");
			CVec start = *GetPos();
			start.x    = joint.x;
			start.z    = joint.z;
			f32 end    = GetAnimEndFrame();
			f32 t      = 1.7f * (GetAnimFrame() / end);
			if (t > 1.f)
				t = 1.f;
			target = joint + (start - joint) * t + (Vec) { 0, 10, 0 };
		} else if (!mRope.IsState(0)) {
			if (mRope.IsState(2) && anim == 0x98) {
				CVec joint = GetJointWorldPos("second_null");
				CVec start = *GetPos();
				if (GetAnimFrame() > 80.f) {
					joint = *GetPos();
					start.y -= mRope.mTargetOffset.y;
					f32 end = GetAnimEndFrame() - 80.f;
					f32 t   = (GetAnimFrame() - 80.f) / end;
					if (t > 1.0f)
						t = 1.0f;
					target = joint + (start - joint) * t + (Vec) { 0, 10, 0 };
				} else {
					start.x = joint.x;
					start.z = joint.z;
					target  = start + (Vec) { 0, 10, 0 };
				}
			} else if (mRope.IsState(6) && anim == 0x24) {
				CVec start = *GetPos();
				CVec joint = GetJointWorldPos("second_null");
				start.x    = joint.x;
				start.z    = joint.z;
				f32 end    = GetAnimEndFrame();
				f32 t      = GetAnimFrame() / end;
				if (t > 1.0f)
					t = 1.0f;
				target = start + (joint - start) * t + (Vec) { 0, 10, 0 };
			} else if (anim == 0x85) {
				CVec joint = GetJointWorldPos("second_null");
				CVec start = *GetPos();
				start.x    = joint.x;
				start.z    = joint.z;
				f32 end    = GetAnimEndFrame();
				f32 t      = 1.7f * (GetAnimFrame() / end);
				if (t > 1.f)
					t = 1.f;
				target = joint + (start - joint) * t + (Vec) { 0, 10, 0 };
			} else {
				CVec joint = GetJointWorldPos("second_null");
				CVec start = *GetPos();
				start.x    = joint.x;
				start.z    = joint.z;
				target     = start + (Vec) { 0, 10, 0 };
			}
		} else if (!mLadder.IsState(0)) {
			if (anim == 0x87) {
				CVec joint = GetJointWorldPos("second_null");
				CVec start = *GetPos();
				start.x    = joint.x;
				start.z    = joint.z;
				f32 end    = GetAnimEndFrame();
				f32 t      = 1.7f * (GetAnimFrame() / end);
				if (t > 1.f)
					t = 1.f;
				target = start + (joint - start) * t + (Vec) { 0, 10, 0 };
			} else if (anim == 0x72 || anim == 0x73 || anim == 0x74) {
				target = GetJointWorldPos("second_null") + (Vec) { 0, 10, 0 };
			} else {
				CVec joint = GetJointWorldPos("second_null");
				CVec start = *GetPos();
				start.x    = joint.x;
				start.z    = joint.z;
				f32 end    = GetAnimEndFrame();
				f32 t      = GetAnimFrame() / end;
				if (t > 1.0f)
					t = 1.0f;
				target = start + (joint - start) * t + (Vec) { 0, 10, 0 };
			}
		} else if (anim == 0x13 || anim == 0x14 || anim == 0x15 || anim == 0x16 || anim == 0x19 || anim == 0x1a || anim == 0x1b) {
			CVec joint = GetJointWorldPos("second_null");
			CVec start = *GetPos();
			start.x    = joint.x;
			start.z    = joint.z;
			target     = start + (Vec) { 0, 10, 0 };
		} else if (anim == 0x18) {
			Vec offset;
			offset.x = mHang.mTargetOffset.x;
			offset.y = -mHang.mTargetOffset.y;
			offset.z = mHang.mTargetOffset.z;
			Mtx rot;
			PSMTXRotRad(rot, 'y', mMoveRotate.y);
			PSMTXMultVec(rot, &offset, &offset);
			CVec end   = GetJointWorldPos("second_null") + offset;
			CVec start = *GetPos();

			start.x      = end.x;
			start.z      = end.z;
			f32 frame    = GetAnimFrame();
			f32 duration = GetAnimEndFrame();
			f32 t        = frame / duration;
			if (t > 1.0f)
				t = 1.0f;
			f32 x = start.x + t * (end.x - start.x), z = start.z + t * (end.z - start.z);
			f32 threshold = .91f * duration;
			f32 elapsed   = GetAnimFrame() - threshold;
			f32 remaining = GetAnimEndFrame() - threshold;
			f32 dy        = elapsed > 0 ? (end.y - start.y) * (elapsed / remaining) : 0.f;
			target        = (Vec) { x, 10.f + (start.y + dy), z };

		} else if (mJump.IsState(9) || mJump.IsState(12) || mJump.IsState(15) || mJump.IsState(17)) {
			target   = *GetPos() + (Vec) { 0, 10, 0 };
			target.y = 10.f + mJump.mArcPosition.y;
		} else if (mJump.IsState(10) || mJump.IsState(13) || mJump.IsState(16)) {
			CVec start = *GetPos();
			CVec arc   = mJump.mArcPosition;
			f32 end    = GetAnimEndFrame();
			f32 t      = GetAnimFrame() / end;
			if (t > 1.0f)
				t = 1.0f;
			target = arc + (start - arc) * t + (Vec) { 0, 10, 0 };
		} else if (mCopter.IsState(7) || mCopter.IsState(8) || mCopter.IsState(9)) {
			CVec joint = GetJointWorldPos("second_null");
			CVec start = *GetPos();
			start.x    = joint.x;
			start.z    = joint.z;
			target     = start + (Vec) { 0, 10, 0 };
		} else if (anim == 0xcea) {
			CVec root   = GetJointWorldPos("second_null") + (Vec) { 0, 10, 0 };
			CVec middle = GetJointWorldPos("l_mabuta_down") + (GetJointWorldPos("r_mabuta_down") - GetJointWorldPos("l_mabuta_down")) / 2.f;
			f32 end     = GetAnimEndFrame();
			f32 t       = GetAnimFrame() / end;
			if (t > 1.0f)
				t = 1.0f;
			target = root + (middle - root) * t;
		} else if (anim == 0x43 || anim == 0x10e) {
			CVec root   = GetJointWorldPos("second_null") + (Vec) { 0, 10, 0 };
			CVec middle = GetJointWorldPos("l_mabuta_down") + (GetJointWorldPos("r_mabuta_down") - GetJointWorldPos("l_mabuta_down")) / 2.f;
			f32 end     = GetAnimEndFrame();
			f32 t       = GetAnimFrame() / end;
			if (t > 1.0f)
				t = 1.0f;
			target = root + (middle - root) * t;
		} else if (anim == 0xed) {
			CVec middle = GetJointWorldPos("l_mabuta_down") + (GetJointWorldPos("r_mabuta_down") - GetJointWorldPos("l_mabuta_down")) / 2.f;
			target      = middle;
		} else if (anim == 0xee) {
			CVec root   = GetJointWorldPos("second_null") + (Vec) { 0, 10, 0 };
			CVec middle = GetJointWorldPos("l_mabuta_down") + (GetJointWorldPos("r_mabuta_down") - GetJointWorldPos("l_mabuta_down")) / 2.f;
			f32 end     = GetAnimEndFrame();
			f32 t       = GetAnimFrame() / end;
			if (t > 1.0f)
				t = 1.0f;
			target = middle + (root - middle) * t;
		} else {
			CVec joint = GetJointWorldPos("second_null");
			CVec start = *GetPos();
			start.x    = joint.x;
			start.y    = joint.y;
			start.z    = joint.z;
			target     = start + (Vec) { 0, 10, 0 };
		}
		CMotionControlCamera& camera = gGame.mMotionControlCamera;
		if (camera.IsAction(CAMACTION_AREA) || camera.IsAction(CAMACTION_MAP)) {
			f32 rate = GetAreaCameraFovRatio(&camera);
			if (rate > 1.f)
				rate = 1.f;
			if (rate < .8f)
				rate = .8f;
			f32 leadX = mHeadOffset * (f32)sin(mMoveRotate.y);
			f32 leadZ = mHeadOffset * (f32)cos(mMoveRotate.y);
			f32 moveX = (7.f * rate) * (mMoveTranslate.x - mLastPos.x);
			f32 moveZ = (7.f * rate) * (mMoveTranslate.z - mLastPos.z);
			target.x += leadX + moveX;
			target.z += leadZ + moveZ;
		}
		f32* coord = &target.x;
		f32* last  = mCameraTarget;
		for (s32 i = 0; i < 3; ++i) {
			f32& old = last[i];
			if (__fpclassifyf(old) == FP_NAN) {
				old = coord[i];
				continue;
			}
			f32 margin = mCameraTargetMargin;
			if (old > coord[i] + margin)
				old += (coord[i] + margin) - old;
			else if (old < coord[i] - margin)
				old += (coord[i] - margin) - old;
			coord[i] = old;
		}
		return target;
	}
	return (Vec) { 0, 0, 0 };
}

// the carry joint's matrix: the worn suit's while he carries at it
// NONMATCHING: retail forms the suit's address before it tests the bit (0x800E59FC), as GameCube retail does
// (0x800B8E2C); the string pool differs too (top of the file)
MtxP fn_800E59DC(XObjChr* chr)
{
	XObj* object;
	if (chr->mLift._58 != 0) {
		object = chr;
	} else if (chr->mSuits.mObjects[chr->mSuits.mCurrent].mStatus.mFlags & 1ULL) {
		object = &chr->mSuits.mObjects[chr->mSuits.mCurrent];
	} else {
		object = chr;
	}
	return object->GetWorldMtx("carry_obj_nll");
}

// where the carried object hangs, in the world
// NONMATCHING: only the string pool differs (top of the file), the name is at the same offset
CVec fn_800E5A2C(XObj* player)
{
	return player->GetWorldPos("carry_obj_nll");
}

// and relative to its joint
// NONMATCHING: as above, the string pool
CVec fn_800E5A48(XObj* player)
{
	return player->GetJointTranslate("carry_obj_nll");
}

// XObjChr::SetMoveDir, stops whatever push is running and keeps the heading he walks towards
// NONMATCHING: only the order of the two argument loads for atan2
void XObjChr::SetMoveDir(const Vec* direction, f32 speed)
{
	StopMoving(this);
	CObj::SetMoveDir(direction, speed);
	CVec horizontal = mMoveSpeed0;
	horizontal.y    = 0.0f;
	if (PSVECMag(&horizontal) > 0.0f) {
		mWalkHeading = WrapAngle(GetYAngle(mMoveTarget0 - mMoveTranslate));
	}
}

// how high the carried object sits: half again his scale, and with a mug the carry joint's height on top
// except while the anims 10 and 11 lift and lower it
// NONMATCHING: the joint name's place, as for fn_800E5A2C
f32 GetPlayerCollisionRadius(XObjChr* chr)
{
	f32 height = 1.5f * chr->mMoveScale.x;
	if (IsCarryingMug(&chr->mLift) && !(chr->GetAnimId() == 11 && chr->GetAnimFrame() < 45.0f)
	    && !(chr->GetAnimId() == 10 && chr->GetAnimFrame() > 22.0f)) {
		CVec scale;
		chr->GetJointScale(chr->FindResNode("carry_obj_nll"), &scale);
		height += 4.0f * scale.x;
	}
	return height;
}

// XObjChr::SetColor, the color goes to everything he wears and carries too. while a costume
// change is running, blend 2 turns into 1 and 1 is dropped; the Wii also tints the two
// extra parts suits 3 and 6 bring
void XObjChr::SetColor(s32 blend, u8 red, u8 green, u8 blue, f32 time)
{
	if (mSuits.mChangeStep != 0) {
		if (blend == 2) {
			blend = 1;
		} else if (blend == 1) {
			return;
		}
	}
	XObj::SetColor(blend, red, green, blue, time);
	mPlug.SetColor(blend, red, green, blue, time);
	mCopterObj.SetColor(blend, red, green, blue, time);
	mPopperObj.SetColor(blend, red, green, blue, time);
	mRadarObj.SetColor(blend, red, green, blue, time);
	mOXObj.SetColor(blend, red, green, blue, time);
	for (s32 i = 0; i < 9; ++i) {
		mSuits.mObjects[i].SetColor(blend, red, green, blue, time);
		if (i == 3 || i == 6) {
			mSuits.mParts[i].SetColor(blend, red, green, blue, time);
		}
	}
	if (IsCarryingMug(&mLift)) {
		mLift.mTarget->SetColor(blend, red, green, blue, time);
	}
}

// between his eyes, a little behind them
// NONMATCHING: the joint names' place, as for fn_800E5A2C
Vec GetPlayerFirstPersonEyePosition(XObjChr* chr)
{
	CVec first  = chr->GetJointPos("L_eye");
	CVec second = chr->GetJointPos("R_eye");
	Vec point   = first + (second - first) / 2.0f;
	point.x -= 1.5f * std::sinf(chr->mMoveRotate.y);
	point.z -= 1.5f * std::cosf(chr->mMoveRotate.y);
	return point;
}

// NONMATCHING: retail keeps the held flag apart from the down flag, this build folds the two
BOOL IsPlayerBlockingEvents(const XObjChr* player)
{
	return IsEventBlocked(player);
}

// resets the plug, keeping its rotation while it's carried
void ResetPlayerPlug(XObjChr* chr)
{
	if (chr->mPlug.mStatus.mFlags & 0x0400000000000000ULL) {
		Vec rotation = (Vec&)chr->mPlug.mMoveRotate;
		chr->mPlug.mStatus.mFlags &= ~0x0400000000000000ULL;
		chr->mPlug.ResetObjectState();
		chr->mPlug.UpdateObject(10);
		chr->mPlug.SetRot(rotation);
		chr->mPlug.mStatus.mFlags |= 0x0400000000000000ULL;
	} else {
		chr->mPlug.ResetObjectState();
		chr->mPlug.UpdateObject(10);
	}
}

// the event call 101: which side of a clear leticker he comes from, 1 for anything else
// NONMATCHING: retail loads the data record ahead of the prologue's stores
s32 GetCharacterObjectApproachResult(XObj* chr, XObj* object)
{
	return object->GetPool() == 9 ? GetClearLetickerApproachSide(object, chr->GetPos()) : 1;
}

// NONMATCHING: retail keeps the angle in f30 and its sine in f29, the build swaps those roles;
// the origin->y store and the surrounding float schedule also differ
void SpawnPlayerDust(XObjChr* player, CVec* origin)
{
	f32 angle  = DEG2RAD * (rand() % 360);
	f32 sine   = (f32)sin(angle);
	f32 vx     = sine * (rand() % 100) / 1000.0f;
	f32 cosine = (f32)cos(angle);
	f32 vz     = cosine * (rand() % 100) / 1000.0f;
	f32 vy     = (rand() % 100) / 800.0f;
	Vec position;
	position.x = origin->x + 16.0f * (vx * (rand() % 100) / 100.0f);
	position.z = origin->z + 16.0f * (vz * (rand() % 100) / 100.0f);
	position.y = origin->y;
	f32 width  = 1.0f + (rand() % 200) / 200.0f;
	Vec size;
	size.x = size.y = width;
	size.z          = 1.0f;
	Vec velocity    = { vx, vy, vz };
	CPtclOne* dust  = SpawnPoolParticle(&player->mDust.mPtcl, &position, &size, &velocity, 0xFFFFFFA0);
	if (dust != NULL) {
		if (player->mGroundType == 10) {
			dust->mAngle      = DEG2RAD * (rand() % 360);
			dust->mAngleSpeed = DEG2RAD * (10 - rand() % 20);
			dust->mColor      = 0xFFFFFFC8;
			dust->mTex        = &player->mTex[1];
		} else {
			dust->mAngle      = DEG2RAD * (rand() % 360);
			dust->mAngleSpeed = DEG2RAD * (20 - rand() % 40);
			dust->mColor      = 0xFFFFFFA0;
			dust->mTex        = &player->mTex[0];
		}
	}
}

// NONMATCHING: the Wii command switch, scene/suit stepping and ordered call set match;
// switch-arm layout and register allocation remain
s32 XObjChr::HandleEventCommand(s32 count, s32* args)
{
	s32 result = 0;
	if (count > 0) {
		switch (args[0]) {
		case 100:
			return mPlug.mConnection;
		case 101: {
			XObj* obj = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			return obj->GetCategory() == 9 ? GetClearLetickerApproachSide(obj, GetPos()) : 1;
		}
		case 102: {
			s32 connection    = args[2];
			XObj* target      = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mLift.mState      = 7;
			mLift.mPlugTarget = target;
			SetLiftPlugConnection(&mLift, connection, FALSE);
			result = -1;
			break;
		}
		case 103: {
			XObj* target = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			SetPos(*target->GetPos());
			SetRotationY(PI + target->mMoveRotate.y);
			s32 connection    = args[2];
			mLift.mState      = 7;
			mLift.mPlugTarget = target;
			SetLiftPlugConnection(&mLift, connection, FALSE);
			mLift._58 = 1;
			do {
				f32 end   = GetAnimEndFrame();
				f32 frame = GetAnimFrame();
				UpdateLiftActionAnimation(&mLift, GetAnimId(), this, 2, frame, end);
				XObj::UpdateObject(2);
				UpdateHeldObject(&mLift, 2);
				mPlug.UpdateObject(2);
				f32 sceneFrame = 2.0f + GetAnimFrame();
				SetModelFrame(this, sceneFrame);
				XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
				if (suit->mStatus.mFlags & 1ULL) {
					SetModelFrame(suit, sceneFrame);
				}
				gGame.mGs.mScene.mHead->PushBack(mObject.m_pScnMdl);
				gGame.mGs.mScene.mHead->PushBack(suit->mObject.m_pScnMdl);
				fn_802AEDA0(&gGame.mGs.mScene, 0);
				gGame.mGs.mScene.mHead->Clear();
			} while (mLift.mState == 7);
			mLift._58 = 0;
			result    = -1;
			break;
		}
		case 104: {
			XObj* target      = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mLift.mState      = 12;
			mLift.mPlugTarget = target;
			result            = -1;
			break;
		}
		case 105:
			if (mPlug.mConnection) {
				PlayWiiSoundEffect(&gGame.mSound, 0xA4, 1.0f, 0.0f);
				mPlug.mConnection = 0;
			}
			break;
		case 106: {
			XObj* target      = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mLift.mState      = 8;
			mLift.mPlugTarget = target;
			result            = -1;
			break;
		}
		case 107:
			(gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mPlug.mConnection = 0;
			result            = -1;
			break;
		case 108: {
			XObj* target      = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mLift.mState      = 9;
			mLift.mPlugTarget = target;
			result            = -1;
			break;
		}
		case 109:
			(gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mPlug.mConnection = 0;
			result            = -1;
			break;
		case 110:
			mPlug.mConnection = 0;
			mPlug.mPlugRot    = 0.0f;
			result            = -1;
			break;
		case 111:
			SetLiftPlugConnection(&mLift, args[1], TRUE);
			break;
		case 120:
			// shows or hides his plug
			if (args[1])
				gGame.SetStatusFlags(0x0040000000000000ULL);
			else
				gGame.ClearStatusFlags(0x0040000000000000ULL);
			break;
		case 200:
			switch (args[1]) {
			case 205:
				mHeadAimRecord.mSnap[0] = mHeadAimRecord.mSnap[1] = 1;
				mHeadAimRecord.mTargetObject                      = NULL;
				mHeadAimRecord.mTarget.x                          = NAN;
				mHeadAimRecord.mCamera                            = NULL;
				mHeadAimRecord.mPitch                             = 0.0f;
				mHeadAimRecord.mYaw                               = DEG2RAD * args[2];
				break;
			case 207:
				mHeadAimRecord.mSnap[0] = mHeadAimRecord.mSnap[1] = 1;
				mHeadAimRecord.mTargetObject                      = NULL;
				mHeadAimRecord.mTarget.x                          = args[2] / 100.0f;
				mHeadAimRecord.mTarget.y                          = args[3] / 100.0f;
				mHeadAimRecord.mTarget.z                          = args[4] / 100.0f;
				mHeadAimRecord.mCamera                            = NULL;
				mHeadAimRecord.mPitch                             = NAN;
				mHeadAimRecord.mYaw                               = NAN;
				break;
			case 208: {
				XObj* target            = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[2]) : NULL);
				mHeadAimRecord.mSnap[0] = mHeadAimRecord.mSnap[1] = 1;
				mHeadAimRecord.mTargetObject                      = target;
				mHeadAimRecord.mTarget.x                          = NAN;
				mHeadAimRecord.mCamera                            = NULL;
				mHeadAimRecord.mPitch                             = NAN;
				mHeadAimRecord.mYaw                               = NAN;
				break;
			}
			case 220: {
				XObj* target            = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[2]) : NULL);
				mHeadAimRecord.mSnap[0] = mHeadAimRecord.mSnap[1] = 1;
				mHeadAimRecord.mTargetObject                      = target;
				mHeadAimRecord.mTarget.x                          = NAN;
				mHeadAimRecord.mCamera                            = NULL;
				mHeadAimRecord.mPitch                             = NAN;
				mHeadAimRecord.mYaw                               = NAN;
				break;
			}
			case 225:
				mHeadAimRecord.mSnap[0] = mHeadAimRecord.mSnap[1] = 1;
				mHeadAimRecord.mTargetObject                      = NULL;
				mHeadAimRecord.mTarget.x                          = NAN;
				mHeadAimRecord.mCamera                            = &gGame.mMotionControlCamera.mCamera;
				mHeadAimRecord.mPitch                             = NAN;
				mHeadAimRecord.mYaw                               = NAN;
				break;
			}
			return 0;
		case 201:
			mHeadAimRecord.mSnap[0] = mHeadAimRecord.mSnap[1] = 2;
			mHeadAimRecord.mTargetObject                      = NULL;
			mHeadAimRecord.mTarget.x                          = NAN;
			mHeadAimRecord.mCamera                            = NULL;
			mHeadAimRecord.mPitch                             = NAN;
			mHeadAimRecord.mYaw                               = NAN;
			mHeadAimRecord.m_2C                               = 0.0f;
			mHeadAimRecord.m_30                               = 0.0f;
			mHeadAimRecord.mRotation.mTarget.Set(0.0f, 0.0f, 0.0f);
			return 0;
		case 202:
			return mHeadAimRecord.mSnap[0] <= 0 && mHeadAimRecord.mSnap[1] <= 0;
		case 300: {
			XObj* target = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mRope.mState = 4;
			if (target != NULL)
				SetPlayerActionTarget(&mRope, target);
			result = -1;
			break;
		}
		case 301: {
			XObj* target   = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mLadder.mState = 4;
			if (target != NULL)
				SetPlayerActionTarget(&mLadder, target);
			result = -1;
			break;
		}
		case 302: {
			XObj* target = (gGame.mEvt.mData.mScript != NULL ? ResolveEventObjectId(&gGame.mEvt.mData, args[1]) : NULL);
			mJump.mState = 14;
			if (target != NULL)
				SetPlayerActionTarget(&mJump, target);
			result = -1;
			break;
		}
		case 303:
			if (args[1])
				mRadar.mState = 1;
			else
				mRadar.mState = 2;
			result = -1;
			break;
		case 400:
			return mAttachmentRequest < 0;
		case 450:
			if (args[1] >= 0 && args[1] < 3)
				mSuits.mSpecial = args[1];
			break;
		case 451:
			return mSuits.mSpecial;
		case 503: {
			s32 item = args[1];
			if (item == 16) {
				if (mAttachment != 4) {
					mAttachmentRequest = 4;
					mAttachmentStep    = 0;
				}
				mScriptAttach = 1;
			} else if (item == 21) {
				if (mAttachment != 5) {
					mAttachmentRequest = 5;
					mAttachmentStep    = 0;
				}
				mScriptAttach = 1;
			} else if (item == 22) {
				if (mAttachment != 6) {
					mAttachmentRequest = 6;
					mAttachmentStep    = 0;
				}
				mScriptAttach = 1;
			} else {
				mLift.mState         = 25;
				mLift.mPendingItemId = item;
			}
			result = -1;
			break;
		}
		case 513:
			return ((u32)(mAttachmentRequest - 4) > 3 && (mLift.mState == 0 || mLift.mState == 4));
		case 500:
			// takes out an item he owns: the toothbrush (16), spoon (21), mug (22) and squirter (56) go on as attachments
			// 4 to 7, anything else he lifts
			if (FindOwnedInventoryItemIndex(mParams.mInventory.mItems, args[1]) >= 0) {
				s32 item = args[1];
				if (item == 16) {
					if (mAttachment != 4) {
						mAttachmentRequest = 4;
						mAttachmentStep    = 0;
					}
				} else if (item == 21) {
					if (mAttachment != 5) {
						mAttachmentRequest = 5;
						mAttachmentStep    = 0;
					}
				} else if (item == 22) {
					if (mAttachment != 6) {
						mAttachmentRequest = 6;
						mAttachmentStep    = 0;
					}
				} else if (item == 56) {
					if (mAttachment != 7) {
						mAttachmentRequest = 7;
						mAttachmentStep    = 0;
					}
				} else {
					mLift.mState         = 21;
					mLift.mPendingItemId = item;
				}
			}
			result = -1;
			break;
		case 510:
			return ((u32)(mAttachmentRequest - 4) > 3 && (mLift.mState == 0 || mLift.mState == 4));
		case 501:
			if (mLift.mTarget) {
				if (GetAttachment() == 4 || GetAttachment() == 5 || GetAttachment() == 6 || GetAttachment() == 7 || GetAttachment() == 8) {
					if (mAttachment != 0) {
						mAttachmentRequest = 0;
						mAttachmentStep    = 0;
					}
				} else if (mLift.mTarget->GetCategory() == 8 && mLift.mTargetState != 15)
					mLift.mState = 20;
			}
			result = -1;
			break;
		case 514:
			return ((u32)(mAttachmentRequest - 4) > 3 && ((mLift.mState == 0 && mLift.mTarget == NULL) || mLift.mState == 4));
		case 502:
			if (mLift.mTarget && mLift.mTarget->GetCategory() == 8)
				mLift.mState = 24;
			result = -1;
			break;
		case 550: {
			Inventory* inventory = &gGame.GetPlayer()->mParams.mInventory;
			inventory->mCompact  = TRUE;
			CompactInventory(inventory);
			break;
		}
		case 551:
			gGame.GetPlayer()->mParams.mInventory.mCompact = FALSE;
			break;
		case 600:
			fn_801105C4(&mPlug, args[1]);
			result = -1;
			break;
		case 601:
			fn_801107AC(&mPlug);
			result = -1;
			break;
		case 700:
			mOnGround &= ~1;
			break;
		case 701:
			mOnGround |= 1;
			break;
		case 702:
			return (mOnGround & 1) ^ 1;
		case 800:
			mBatteryDrains = 1;
			break;
		case 801:
			mBatteryDrains = 0;
			break;
		case 802:
			return mBatteryDrains;
		case 850:
			mParams._1C[0] = 1;
			break;
		case 851:
			mParams._1C[0] = 0;
			break;
		case 852:
			return (s32)mParams._1C[0] > 0;
		case 900:
			mSquirterContent = args[1];
			mItemTintWord    = ((u32)args[2] << 24) | ((u32)args[3] << 16) | ((u32)args[4] << 8) | 255;
			break;
		case 901:
			mCameraTargetMarginSetting = args[1] / 100.f;
			break;
		case 902:
			XActPopper* popper = &mPopper;
			for (s32 i = 0; i < 10; ++i)
				ResetPopperShot(&popper->mShots.mShot[i]);
			break;
		case -1:
			ResetPlayerAttachment(this, 17);
			break;
		case -2: {
			CVec position = GetJointWorldPos("second_null");
			SetPos(position);
			if (mSuits.mObjects[mSuits.mCurrent].mStatus.mFlags & 1ULL) {
				mSuits.mObjects[mSuits.mCurrent].SetPos(GetJointWorldPos("second_null"));
			}
			_969C = 1;
			break;
		}
		}
	}
	return result;
}

// the highest floor of the object under a floor group that's still below chibi robo,
// stops early on the preferred one, -1 for none. The contact flag is read off the group's own entry
// NONMATCHING: retail recomputes owner + group inside the loop, this build hoists it
s32 FindPlayerSupportingFloor(XObjChr* chr, s32 group, s32 preferred)
{
	s32 result = -1;
	if (chr->mFloorContactObjects[group] >= 0) {
		XObj* owner = gGame.mXObjs.mObjects[chr->mFloorContactObjects[group]];
		f32 best    = NAN;
		for (int i = 0; owner->mFloors[i].mId != -1; i++) {
			if ((owner->mFloors[group].mFlags & 1) && (owner->mFloorMasks[group] & (1 << i))) {
				if ((fpclassify(best) == FP_NAN || owner->mFloorHeights[i] >= best)
				    && owner->mFloorHeights[i] <= 1.0f + chr->mMoveTranslate.y) {
					best   = owner->mFloorHeights[i];
					result = i;
					if (i == preferred)
						break;
				}
			}
		}
	}
	return result;
}

// the ground type under chibi robo, from what he hangs or climbs on, the object he stands
// on, or else the map triangle under him. 13 and up count as none
// NONMATCHING: only register allocation still differs
s32 GetPlayerGroundType(XObjChr* chr)
{
	s32 type = 0;
	if (chr->mHang.mState == 5 && chr->mHang.mTarget != NULL) {
		XObj* owner = chr->mHang.mTarget;
		type        = owner->mFloors->mMaterial;
	} else if (chr->mRope.mState == 5 && chr->mRope.mTarget != NULL) {
		XObj* owner = chr->mRope.mTarget;
		type        = owner->mFloors->mMaterial;
	} else if (chr->mLadder.mState == 5 && chr->mLadder.mTarget != NULL) {
		XObj* owner = chr->mLadder.mTarget;
		type        = owner->mFloors->mMaterial;
	} else if (chr->mFloorContactObjects[0] >= 0) {
		XObj* owner = gGame.mXObjs.mObjects[chr->mFloorContactObjects[0]];
		f32 best    = NAN;
		for (s32 i = 0; owner->mFloors[i].mId != -1; ++i) {
			if ((owner->mFloors[i].mFlags & 1) && (owner->mFloorMasks[0] & (1U << i))
			    && (__fpclassifyf(best) == FP_NAN || owner->mFloorHeights[i] > best)) {
				f32 height = owner->mFloorHeights[i];
				if (height <= 1.0f + chr->mMoveTranslate.y) {
					best = height;
					type = owner->mFloors[i].mMaterial;
				}
			}
		}
	}
	type &= 0xFF;
	if (type == 0 && chr->mFloorHit.mTriangle >= 0 && chr->mFloorHit.mTrigon >= 0) {
		type = GetMapTriangleFloorType((XObjMap*)gGame.mXObjs.mPools[3].mObjects, chr->mFloorHit.mTriangle);
	}
	if (type >= 13)
		type = 0;
	return type;
}

void SetAttachmentCountById(AttachmentValues* values, s32 id, s32 value)
{
	values->SetCount(id, value);
}

// out of battery: the battery is flat and the gauge on screen has run down to it
BOOL IsPlayerStopped(const XObjChr* chr)
{
	return IsStopped(chr);
}

BOOL IsPlayerFlashingFromHit(XObjChr* chr)
{
	return chr->mFlashTimer > 0;
}

// hit, flinches when he's free to and starts the flash timer. The Wii adds two carry states he may flinch
// from and flinches only while the player status allows it
void ApplyPlayerHitReaction(XObjChr* chr, BOOL start, BOOL cancel, f32 value)
{
	if (!gGame.GetStatusFlags(0xC00ULL) && chr->mAttachmentRequest < 0 && gGame.mEvt.mData.mScript == NULL) {
		if (start && (chr->mLift.mState == 0 || chr->mLift.mState == 4 || chr->mLift.mState == 29 || chr->mLift.mState == 31)
		    && chr->mHang.mState == 0 && chr->mJump.mState == 0 && chr->mLadder.mState == 0 && chr->mRope.mState == 0
		    && chr->mPush.mState == 0 && chr->mTumble.mState == 0 && chr->mCopter.mState == 0
		    && (chr->mPopper.mState == 0 || chr->mPopper.mState == 4 || chr->mPopper.mState == 8) && chr->mRadar.mState == 0) {
			if (chr->mLift.mState == 0)
				chr->SetAnim(0xD4, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			else
				chr->SetAnim(0x94, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			if (chr->mPlayerStatus.mFlags & 0x20000000)
				chr->mTumble.mState = 8;
		} else if (cancel) {
			if (chr->mHang.mState == 5)
				chr->mHang.mState = 8;
			else if (chr->mLadder.mState == 5)
				chr->mLadder.mState = 8;
			else if (chr->mRope.mState == 5)
				chr->mRope.mState = 7;
		}
	}
	if (0.0f != value) {
		chr->mFlashTimer  = gRefreshRate;
		chr->mFlashCount  = 0;
		chr->mHitStrength = value;
	}
}

// XObjChr::OnHitFromPosition, hit from a position. flashes what he carries instead when he lifts something
void XObjChr::OnHitFromPosition(const Vec&, f32 strength)
{
	if (IsCarryingMug(&mLift)) {
		mLift.mTarget->SetColor(1, 150, 150, 0, 0.0f);
		mLift.mTarget->SetColor(1, 0, 0, 0, 0.2f);
	} else if (mFlashTimer <= 0) {
		ApplyPlayerHitReaction(this, TRUE, TRUE, strength);
	}
}

f32 fn_800D1740(f32 x)
{
	return nw4r::math::FAbs(x);
}

// nonzero while the plug sits in a socket
s32 GetPlayerPlugConnection(const XObjPlug* plug)
{
	return plug->mConnection;
}

// the cord's pull on the player while the plug is connected
CVec* GetPlayerPlugCordPull(XObjPlug* plug)
{
	return &plug->mCord.mPull;
}

// unplug: only the socket flag; the GameCube's ClearPlugState also reset the joint,
// the Wii's joint handling lives in ExecCallbackB instead
void ResetPlayerPlugState(XObjPlug* plug, BOOL resetJoint)
{
	plug->mConnection = 0;
}

// the vertex position of the map triangle a floor hit rests on
void fn_800DB958(XObjMap* map, XObjMapHit* hit, Vec* out)
{
	TRIGON_INFO* tri = &map->mTrigon.mTri[hit->mTriangle];
	tri->mGetVtx(tri, out);
}

// NONMATCHING: retail scales in paired singles (psq_l, ps_muls0, psq_st); our nw4r VEC3Scale
// multiplies x, y and z one by one
void ScaleVectorInPlace(Vec* value, f32 scale)
{
	nw4r::math::VEC3Scale((nw4r::math::VEC3*)value, (nw4r::math::VEC3*)value, scale);
}

u32 GetObjectMarkerOverride(XObj* object)
{
	return object->mAnmQueue.mMarkerOverride;
}

u32 GetMaskedObjectMarkerOverride(XObj* object, u32 mask)
{
	return object->mAnmQueue.mMarkerOverride & mask;
}

} // extern "C"

// NONMATCHING: identical except our compiler appends a dead blr after the tail call
void XObjAttachment::DrawWithView(Mtx view)
{
	if (mVisible) {
		XObj::DrawWithView(view);
	}
}

void XObjAttachment::Hide()
{
	mVisible = FALSE;
}

// _1BC, the guarded cull mode forward: himself, the plug, the visible attachments and the
// suit he wears, plus the extra part suits 3 and 6 bring
void XObjChr::vf1BC(s32 mode)
{
	XObj::vf1BC(mode);
	if (mPlug.HasModel()) {
		mPlug.vf1BC(mode);
	}
	if (mCopterObj.mVisible) {
		mCopterObj.vf1BC(mode);
	}
	if (mPopperObj.mVisible) {
		mPopperObj.vf1BC(mode);
	}
	if (mRadarObj.mVisible) {
		mRadarObj.vf1BC(mode);
	}
	if (mOXObj.mVisible) {
		mOXObj.vf1BC(mode);
	}
	XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
	if (suit->mStatus.mFlags & 1ULL) {
		suit->vf1BC(mode);
		if (mSuits.mCurrent == 3 || mSuits.mCurrent == 6) {
			mSuits.mParts[mSuits.mCurrent].vf1BC(mode);
		}
	}
}

// _1C0, the same forward at the tag-preserving cull mode slot
void XObjChr::SetCullMode(s32 mode)
{
	XObj::SetCullMode(mode);
	if (mPlug.HasModel()) {
		mPlug.SetCullMode(mode);
	}
	if (mCopterObj.mVisible) {
		mCopterObj.SetCullMode(mode);
	}
	if (mPopperObj.mVisible) {
		mPopperObj.SetCullMode(mode);
	}
	if (mRadarObj.mVisible) {
		mRadarObj.SetCullMode(mode);
	}
	if (mOXObj.mVisible) {
		mOXObj.SetCullMode(mode);
	}
	XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
	if (suit->mStatus.mFlags & 1ULL) {
		suit->SetCullMode(mode);
		if (mSuits.mCurrent == 3 || mSuits.mCurrent == 6) {
			mSuits.mParts[mSuits.mCurrent].SetCullMode(mode);
		}
	}
}

// _1C4, and back to the materials' own cull modes
void XObjChr::ResetCullMode()
{
	XObj::ResetCullMode();
	if (mPlug.HasModel()) {
		mPlug.ResetCullMode();
	}
	if (mCopterObj.mVisible) {
		mCopterObj.ResetCullMode();
	}
	if (mPopperObj.mVisible) {
		mPopperObj.ResetCullMode();
	}
	if (mRadarObj.mVisible) {
		mRadarObj.ResetCullMode();
	}
	if (mOXObj.mVisible) {
		mOXObj.ResetCullMode();
	}
	XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
	if (suit->mStatus.mFlags & 1ULL) {
		suit->ResetCullMode();
		if (mSuits.mCurrent == 3 || mSuits.mCurrent == 6) {
			mSuits.mParts[mSuits.mCurrent].ResetCullMode();
		}
	}
}

// the battery warning's colour ramp: up the first 64 vertices and back down the rest
static inline u16 ShadeBatteryWarning(u32* colors, u32 color, f32 alpha, const XObjChr* player)
{
	u16 n = 0;
	for (int turn = 0; turn < 4; ++turn)
		for (int step = 0; step < 16; ++step) {
			colors[n]     = color | (u32)(alpha * ((1.f / 128) * n) * player->mBatteryWarningFade);
			colors[n + 1] = color;
			n += 2;
		}
	for (int turn = 0; turn < 4; ++turn)
		for (int step = 0; step < 16; ++step) {
			colors[n]     = color | (u32)(alpha * (1.f - (1.f / 128) * (turn * 32 + step)) * player->mBatteryWarningFade);
			colors[n + 1] = color;
			n += 2;
		}
	return n;
}

// NONMATCHING: effect calls, spiral geometry and color ramps are present; float
// register allocation and the compiler's unrolled loop schedule still differ
void XObjChr::DrawObjectEffects()
{
	if (gGame.GetStatusFlags(0x0040000000000000ULL))
		mPlug.DrawObjectEffects();
	mCopterObj.DrawObjectEffects();
	mPopperObj.DrawObjectEffects();
	mRadarObj.DrawObjectEffects();
	mOXObj.DrawObjectEffects();
	if (mBatteryWarningFade > 0) {
		f32 radius = 1.2f * GetPlayerCollisionRadius(this);
		CVec from  = GetJointPos(FindResNode("koshi_model"));
		CVec to    = GetJointPos(FindResNode("head"));
		if (mLift.mState && IsCarryingMug(&mLift)) {
			from.x = mLift.mTarget->GetPos()->x;
			from.z = mLift.mTarget->GetPos()->z;
			Vec up = { 0, 1, 0 };
			to     = from + up;
		}
		f32 yaw = atan2(to.x - from.x, to.z - from.z);
		f32 dy = to.y - from.y, dz = to.z - from.z, dx = to.x - from.x;
		f32 pitch = atan2(nw4r::math::FSqrt(dx * dx + dz * dz), nw4r::math::FSqrt(dy * dy));
		pitch     = dy < 0 ? HALF_PI - pitch : pitch - HALF_PI;
		Mtx trans, scale, rotY, rotX, model;
		PSMTXTrans(trans, from.x, from.y, from.z);
		PSMTXScale(scale, 1, 1, 1);
		PSMTXRotRad(rotY, 'y', yaw);
		PSMTXRotRad(rotX, 'x', pitch);
		PSMTXConcat(trans, rotY, model);
		PSMTXConcat(model, rotX, model);
		PSMTXConcat(model, scale, model);
		Vec vertices[256];
		u32 colors[256];
		f32 z = -3, phase = mBatteryWarningAngle;
		u16 n = 0;
		for (int turn = 0; turn < 8; ++turn)
			for (int step = 0; step < 16; ++step) {
				vertices[n].x = (2.f * (1.f - mBatteryWarningFade) + radius) * std::sinf((TWO_PI / 16) * step);
				vertices[n].y = (2.f * (1.f - mBatteryWarningFade) + radius) * std::cosf((TWO_PI / 16) * step);
				vertices[n].z = z;
				f32 wave      = phase;
				while (wave < 0.0f)
					wave += TWO_PI;
				while (wave >= TWO_PI)
					wave -= TWO_PI;
				if (wave > PI)
					wave = 0;
				vertices[n + 1].x = vertices[n].x;
				vertices[n + 1].y = vertices[n].y;
				vertices[n + 1].z = vertices[n].z - 1.5f * std::sinf(wave);
				z += .08f;
				phase += DEG2RAD * 30;
				n += 2;
			}
		PSMTXMultVecArray(model, vertices, vertices, n);
		CGs& gs = gGame.mGs;
		n       = ShadeBatteryWarning(colors, 0xff000000, 200, this);
		gs.mCurRenderState->SetCullMode((GXCullMode)0);
		gs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		DrawGsColoredTrianglePrimitive(&gs, GX_TRIANGLESTRIP, gs.mCamera->mViewMtx, vertices, colors, n);
		n = ShadeBatteryWarning(colors, 0xffffff00, 255, this);
		gs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)2, (GXBlendFactor)4, (GXLogicOp)15);
		DrawGsColoredTrianglePrimitive(&gs, GX_TRIANGLESTRIP, gs.mCamera->mViewMtx, vertices, colors, n);
		gs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		gs.mCurRenderState->SetCullMode((GXCullMode)2);
	}
	DrawTumbleRing(&mTumble.mFade, (Vec) { mMoveTranslate.x, mFloorHit.mHeight, mMoveTranslate.z }, mMoveRotate.y);
	DrawRadarTargetBeam(&mRadar);
	DrawPopperShotParticles(&mPopper);
	mDust.vf08(&gGame.mGs);
	DrawParticlePool(&mDust.mPtcl, &gGame.mGs);
	DrawSpiralTrail(&lbl_8045BBD0, *GetPos());
}

static inline void DrawPlayerLiftCylinder(u32 color, const Vec& pos, const Vec& rotation, const Vec& size)
{
	DrawGsCylinder(&gGame.mGs, color, 16, pos.x, pos.y, pos.z, rotation.x, rotation.y, rotation.z, size.x, size.y, size.z);
}

// NONMATCHING: the floor, lift and player collision draws are present; matrix
// temporary order and the remaining render-state schedule differ
void XObjChr::DrawCollisionShapes()
{
	SetGsChannelEnabled(&gGame.mGs, 0, FALSE);
	gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
	gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)7, FALSE);
	PrimVertex triangle[3] = {
		{ mFloorTriangle[0], 0xFF000080 },
		{ mFloorTriangle[1], 0x00FF0080 },
		{ mFloorTriangle[2], 0x0000FF80 },
	};
	DrawGsTriangleVertices(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, triangle, 3);
	SetGsChannelEnabled(&gGame.mGs, 0, TRUE);
	gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
	gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)3, TRUE);
	if (mLift.mState != 0) {
		if (IsCarryingToothbrush(&mLift)) {
			CVec pos = mLift.mTarget->GetJointPos("null");
			DrawPlayerLiftCylinder(0x00FFFF80, pos, (Vec) { HALF_PI, 0.0f, 0.0f }, (Vec) { 3.0f, 3.0f, 1.0f });
		}
		if (IsCarryingSpoon(&mLift)) {
			f32 yaw = mMoveRotate.y;
			Vec pos = *GetPos();
			pos.x += 3.0f * (f32)sin(yaw);
			pos.z += 3.0f * (f32)cos(yaw);
			DrawPlayerLiftCylinder(0x00FFFF80, pos, (Vec) { HALF_PI, 0.0f, 0.0f }, (Vec) { 1.0f, 1.0f, 1.0f });
		}
		if (IsCarryingSquirter(&mLift)) {
			f32 yaw = mMoveRotate.y;
			Vec pos = *GetPos();
			pos.x += 2.0f * (f32)sin(yaw);
			pos.z += 2.0f * (f32)cos(yaw);
			DrawPlayerLiftCylinder(0x00FFFF80, pos, (Vec) { HALF_PI, 0.0f, 0.0f }, (Vec) { 2.0f, 2.0f, 1.0f });
			pos.x += 2.0f * (f32)sin(yaw);
			pos.z += 2.0f * (f32)cos(yaw);
			pos.y += 7.0f;
			DrawPlayerLiftCylinder(0x00FFFF80, pos, (Vec) { HALF_PI, 0.0f, 0.0f }, (Vec) { 2.0f, 2.0f, 3.0f });
			if (IsCarryingSquirter(&mLift)) {
				s32 anim = GetAnimId();
				if (anim == 0x8C2 || anim == 0x8C3 || anim == 0x8C4 || anim == 0x8C5) {
					XObj* object             = mLift.mTarget;
					nw4r::g3d::ResNode atari = object->FindResNode("atari");
					CVec origin              = object->GetJointPos(atari);
					CVec tip                 = object->GetJointPos("saki");
					CVec delta               = tip - origin;
					if (PSVECMag(&delta) > 0.1f) {
						CVec scale = object->GetJointScale(atari);
						DrawPlayerLiftCylinder(mItemTintWord, origin, (Vec) { HALF_PI, 0.0f, 0.0f },
						                       (Vec) { scale.x, scale.z, 0.5f * scale.y });
					}
				}
			}
		}
	}
	if (mStatus.mFlags & 0x0200000000000000ULL) {
		SetGsChannelEnabled(&gGame.mGs, 0, TRUE);
		gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)3, TRUE);
		CVec pos(mMoveTranslate);
		Vec offset   = mMoveScale * GetFloorCenterOffset(&mFloors, 0);
		Vec extent   = mMoveScale * GetFloorExtent(&mFloors, 0);
		f32 floorYaw = DEG2RAD * mFloors->mYawDegrees;
		f32 yaw      = mMoveRotate.y + floorYaw;
		pos.x        = mMoveTranslate.x + 0.5f * extent.x * (f32)sin(mMoveRotate.y);
		pos.z        = mMoveTranslate.z + 0.5f * extent.z * (f32)cos(mMoveRotate.y);
		Mtx translate, shift, turn, tilt, scale, model, view;
		PSMTXTrans(translate, pos.x, pos.y, pos.z);
		PSMTXTrans(shift, offset.x, offset.y, offset.z);
		PSMTXScale(scale, 0.9f * extent.x, extent.y, 0.9f * extent.z);
		PSMTXRotRad(turn, 'y', yaw);
		PSMTXRotRad(tilt, 'x', HALF_PI);
		PSMTXConcat(translate, turn, model);
		PSMTXConcat(model, shift, model);
		PSMTXConcat(model, scale, model);
		PSMTXConcat(model, tilt, model);
		PSMTXConcat(gGame.mGs.mCamera->mViewMtx, model, view);
		DrawGsCylinderWithMatrix(&gGame.mGs, view, 0x9696FF60, 16);
		XObj::DrawCollisionShapes();
		if (gGame.GetStatusFlags(0x0040000000000000ULL))
			mPlug.DrawCollisionShapes();
		ClearActiveObjectFloors(&mPlug);
	}
}

void XObjChr::DrawScreenOverlay()
{
	XObj::DrawScreenOverlay();
	DrawPopperShotRings(&mPopper);
	fn_8010E548(&mRadar);
	if (!(gGame.GetStatusFlags(0x100)))
		DrawPlayerLookMarker(&mLook);

	if (!gGame.mMotionControlCamera.IsAction(CAMACTION_SCROLL2) && mGaugeTime > 0.0f) {
		Vec offset = { 0.0f, 0.0f, 0.0f };
		f32 x, y;
		ProjectOffsetToScreen(&offset, &x, &y, NULL, NULL);
		f32 radius   = 8.0f;
		f32 width    = 70.0f - radius;
		f32 left     = x - width / 2.0f;
		f32 duration = (f32)(s32)GetInteractionParameter(0) / 100.0f;
		f32 fraction = mGaugeTime / (gRefreshRate * duration);
		gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)7, TRUE);
		gGame.mGs.mCurRenderState->SetLineWidth(30, (GXTexOffset)5);
		DrawGsCircle(&gGame.mGs, 16, 0x00FF0064, 0x00FF0064, left - radius, y, 0.0f, 2.0f * radius, 2.0f * radius, 0.0f, 0.0f, 0.0f);
		DrawGsLineSegment(&gGame.mGs, NULL, left - 2.0f, y, 0.0f, 0x00FF0064, left + width * fraction, y, 0.0f, 0x00FF0064);
		DrawGsLineSegment(&gGame.mGs, NULL, width * fraction + (left - 2.0f), y, 0.0f, 0x64, left + width, y, 0.0f, 0x64);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)1, FALSE);
		gGame.mGs.mCurRenderState->SetLineWidth(42, (GXTexOffset)5);
		DrawGsCircle(&gGame.mGs, 16, 0x96, 0x96, left - radius, y, 0.0f, 2.3f * radius, 2.3f * radius, 0.0f, 0.0f, 0.0f);
		DrawGsLineSegment(&gGame.mGs, NULL, left - 2.0f, y, 0.0f, 0x96, left + width + 2.0f, y, 0.0f, 0x96);
		gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)3, FALSE);
		gGame.mGs.mCurRenderState->SetLineWidth(12, (GXTexOffset)5);
	}
	if (!gGame.mMotionControlCamera.IsAction(CAMACTION_SCROLL2) && (GetAnimId() == 0x7A || GetAnimId() == 0xCA)) {
		Vec offset = { 0.0f, 0.0f, 0.0f };
		f32 x, y;
		ProjectOffsetToScreen(&offset, &x, &y, NULL, NULL);
		f32 radius   = 8.0f;
		f32 width    = 80.0f - radius;
		f32 left     = x - width / 2.0f;
		f32 fraction = GetAnimFrame() / GetAnimEndFrame();
		u32 color;
		if (fraction <= 0.6f)
			color = 0xFFC80064;
		else
			color = 0xFF000064;
		gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)7, TRUE);
		gGame.mGs.mCurRenderState->SetLineWidth(30, (GXTexOffset)5);
		DrawGsCircle(&gGame.mGs, 16, color, color, left - radius, y, 0.0f, 2.0f * radius, 2.0f * radius, 0.0f, 0.0f, 0.0f);
		DrawGsLineSegment(&gGame.mGs, NULL, left - 2.0f, y, 0.0f, color, left + width * fraction, y, 0.0f, color);
		DrawGsLineSegment(&gGame.mGs, NULL, width * fraction + (left - 2.0f), y, 0.0f, 0x64, left + width, y, 0.0f, 0x64);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)1, FALSE);
		gGame.mGs.mCurRenderState->SetLineWidth(42, (GXTexOffset)5);
		DrawGsCircle(&gGame.mGs, 16, 0x96, 0x96, left - radius, y, 0.0f, 2.3f * radius, 2.3f * radius, 0.0f, 0.0f, 0.0f);
		DrawGsLineSegment(&gGame.mGs, NULL, left - 2.0f, y, 0.0f, 0x96, left + width + 2.0f, y, 0.0f, 0x96);
		gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, (GXCompare)3, FALSE);
		gGame.mGs.mCurRenderState->SetLineWidth(12, (GXTexOffset)5);
	}
	s32 row = 0;
	for (s32 i = 0; i < 10; ++i) {
		if (gPointParticleSlots[i] != NULL) {
			DrawPointParticleDisplay(gPointParticleSlots[i], (f32)row);
			if (gPointParticleSlots[i]->mType != 1)
				++row;
		}
	}
}

// _1A0, the dst-alpha flags go to every model he carries: the plug and attachments when
// they have one, all nine suits and their extra parts
void XObjChr::ApplyMaterialPresets(const u32* flags)
{
	XObj::ApplyMaterialPresets(flags);
	if (mPlug.HasModel()) {
		mPlug.ApplyMaterialPresets(flags);
	}
	if (mCopterObj.HasModel()) {
		mCopterObj.ApplyMaterialPresets(flags);
	}
	if (mPopperObj.HasModel()) {
		mPopperObj.ApplyMaterialPresets(flags);
	}
	if (mRadarObj.HasModel()) {
		mRadarObj.ApplyMaterialPresets(flags);
	}
	if (mOXObj.HasModel()) {
		mOXObj.ApplyMaterialPresets(flags);
	}
	for (s32 i = 0; i < 9; i++) {
		if (mSuits.mObjects[i].HasModel()) {
			mSuits.mObjects[i].ApplyMaterialPresets(flags);
		}
		if (mSuits.mParts[i].HasModel()) {
			mSuits.mParts[i].ApplyMaterialPresets(flags);
		}
	}
}

// _1A4, the fade on himself and every model he carries, the GameCube's
// XObjChr::SetDestinationAlpha with the suit parts added
void XObjChr::SetDestinationAlpha(BOOL enabled, u8 value)
{
	XObj::SetDestinationAlpha(enabled, value);
	if (mPlug.HasModel()) {
		mPlug.SetDestinationAlpha(enabled, value);
	}
	if (mCopterObj.HasModel()) {
		mCopterObj.SetDestinationAlpha(enabled, value);
	}
	if (mPopperObj.HasModel()) {
		mPopperObj.SetDestinationAlpha(enabled, value);
	}
	if (mRadarObj.HasModel()) {
		mRadarObj.SetDestinationAlpha(enabled, value);
	}
	if (mOXObj.HasModel()) {
		mOXObj.SetDestinationAlpha(enabled, value);
	}
	for (s32 i = 0; i < 9; i++) {
		if (mSuits.mObjects[i].HasModel()) {
			mSuits.mObjects[i].SetDestinationAlpha(enabled, value);
		}
		if (mSuits.mParts[i].HasModel()) {
			mSuits.mParts[i].SetDestinationAlpha(enabled, value);
		}
	}
}

// NONMATCHING: retail keeps a second table cursor in r22 and uses a 0x140-byte frame; the build uses one cursor,
// a 0x130-byte frame and different saved registers, with one redundant sign extension in the item-sound path
PlayerFrameParticle ProcessPlayerFrameEvents(XObj* object, FrameEventTime* frames, const FrameEvent* table)
{
	PlayerFrameParticle particle = { -1 };
	s32 anim                     = object->GetAnimId();
	if (anim == 0xCFA || anim == 0xCFD)
		anim = 0x12;
	FrameEventTime time;
	if (frames != NULL) {
		time.mFrame     = frames->mFrame;
		time.mLastFrame = frames->mLastFrame;
	} else {
		time.mFrame     = object->GetAnimFrame();
		time.mLastFrame = time.mFrame - 1.0f;
	}
	for (const FrameEvent* event = table; event->mAnim >= 0; ++event) {
		s32 result = 0;
		if (anim == event->mAnim && event->mWhenAnimMatches != NULL)
			result = event->mWhenAnimMatches(object, &time, event);
		else if (anim != event->mAnim && event->mWhenAnimDiffers != NULL)
			result = event->mWhenAnimDiffers(object, &time, event);
		if (result > 0) {
			XObjChr* player = gGame.GetPlayer();
			if (event->mId == 0x74 && anim == 7 && player->mLift.mTarget != NULL) {
				XObj* held = player->mLift.mTarget;
				if ((s16)held->GetPool() == 8) {
					s8 material = GetItemSoundIndex(held->GetItem(), 0);
					if (material >= 0)
						PlayWiiSoundEffect(&gGame.mSound, GetMaterialSoundId(material), event->mVolume / 255.0f, 0.0f);
				} else {
					PlayWiiSoundEffect(&gGame.mSound, GetMaterialSoundId(0), event->mVolume / 255.0f, 0.0f);
				}
			} else {
				PlayWiiSoundEffect(&gGame.mSound, event->mId, event->mVolume / 255.0f, 0.0f);
			}
			if (event->mId == 0x72) {
				particle.mCode      = 0x18;
				particle.mTranslate = player->GetJointWorldPos("neck") + (Vec) { 0.0f, 2.0f, 0.0f };
				particle.mScale     = *player->GetScale();
				particle.mRotate    = player->mMoveRotate;
			} else if (event->mId == 0x73) {
				particle.mCode      = 0x19;
				particle.mTranslate = player->GetJointWorldPos("neck") + (Vec) { 0.0f, 2.0f, 0.0f };
				particle.mScale     = *player->GetScale();
				particle.mRotate    = player->mMoveRotate;
			} else if (event->mId == 0xA5 && (anim == 0x9F || anim == 0x15C)) {
				const Vec& tint = player->mAnmQueue.mColorStep[0].mValue;
				u32 color       = ((u32)tint.x << 24) | ((u32)tint.y << 16) | ((u32)tint.z << 8);
				if (color < 0xFFFFFF00) {
					particle.mCode      = 0x55;
					particle.mTranslate = player->GetJointWorldPos("carry_obj_nll");
					particle.mTranslate.x += 2.4f * (f32)sin(player->mMoveRotate.y);
					particle.mTranslate.z += 2.4f * (f32)cos(player->mMoveRotate.y);
					particle.mTranslate.y += 0.5f;
					particle.mScale  = *player->GetScale();
					particle.mRotate = player->mMoveRotate;
				}
			}
		} else if (result < 0) {
			StopWiiSfx(&gGame.mSound, event->mId, 0.0f);
		}
	}
	return particle;
}

// drops the stale object indexes first, then draws himself or the current suit and the
// attachments; the popper turns with the camera while the menu flag is up
// NONMATCHING: retail's register and schedule residue over the five index cleanups
void XObjChr::DrawWithView(Mtx view)
{
	if (mHitObjectIndex >= 0 && !(gGame.mXObjs.mObjects[mHitObjectIndex]->mStatus.mFlags & 1ULL)) {
		mHitObjectIndex = -1;
	}
	if (mFloorContactObjects[0] >= 0 && !(gGame.mXObjs.mObjects[mFloorContactObjects[0]]->mStatus.mFlags & 1ULL)) {
		mFloorContactObjects[0] = mFloorContactObjects[1] = -1;
	}
	if (mFloorContactObjects[2] >= 0 && !(gGame.mXObjs.mObjects[mFloorContactObjects[2]]->mStatus.mFlags & 1ULL)) {
		mFloorContactObjects[2] = -1;
	}
	if (mActionObjectIndex >= 0 && !(gGame.mXObjs.mObjects[mActionObjectIndex]->mStatus.mFlags & 1ULL)) {
		mActionObjectIndex = -1;
	}
	if (mPreviousContactObject >= 0 && !(gGame.mXObjs.mObjects[mPreviousContactObject]->mStatus.mFlags & 1ULL)) {
		mPreviousContactObject = -1;
	}
	if (gGame.mMotionControlCamera.GetMapDistance() < 1.0f) {
		return;
	}
	XObjDress* suit = &mSuits.mObjects[mSuits.mCurrent];
	if (!(suit->mStatus.mFlags & 1ULL) || mSuits.mChangeStep == 3) {
		XObj::DrawWithView(view);
	} else {
		suit->DrawWithView(view);
		if (m_9C8 == 0 && (mSuits.mCurrent == 3 || mSuits.mCurrent == 6)) {
			mSuits.mParts[mSuits.mCurrent].DrawWithView(view);
		}
	}
	if (!(gGame.GetStatusFlags(0x100) && mLift.mState == 4 && IsLiftTargetPlug(&mLift))) {
		// no plug in this lift state
		if (gGame.GetStatusFlags(0x0040000000000000ULL)) {
			mPlug.DrawWithView(view);
		}
	}
	mCopterObj.DrawWithView(view);
	if (gGame.GetStatusFlags(0x100)) {
		Mtx rotation;
		Mtx combined;
		PSMTXRotRad(rotation, 'x', -gGame.mMotionControlCamera.mCamera.mView.mAngle.x);
		if (view != NULL) {
			PSMTXConcat(rotation, view, combined);
		} else {
			PSMTXConcat(rotation, gGame.mMotionControlCamera.mCamera.mViewMtx, combined);
		}
		mPopperObj.DrawWithView(combined);
	} else {
		mPopperObj.DrawWithView(view);
	}
	mRadarObj.DrawWithView(view);
	mOXObj.DrawWithView(view);
}

// the eye highlight would light the reflection, so it goes off for the draw and back on
void XObjChr::DrawReflection(Mtx view)
{
	if (gGame.mMotionControlCamera.GetMapDistance() < 1.0f) {
		return;
	}
	if (gGame.GetStatusFlags(0x100)) {
		vf28C(0);
	}
	DrawWithView(view);
	if (gGame.GetStatusFlags(0x100)) {
		vf28C(1);
	}
	if (gGame.GetStatusFlags(0x0040000000000000ULL)) {
		mPlug.DrawReflection(view);
	}
	mCopterObj.DrawReflection(view);
	mPopperObj.DrawReflection(view);
	mRadarObj.DrawReflection(view);
	mOXObj.DrawReflection(view);
}

// the carried object's shadow while he holds something up, his own otherwise
void XObjChr::DrawGroundShadow(f32 opacity)
{
	if (gGame.mMotionControlCamera.GetMapDistance() < 1.0f) {
		return;
	}
	if (mStatus.mFlags & 4) {
		if (gGame.GetStatusFlags(0x0040000000000000ULL)) {
			mPlug.DrawGroundShadow(opacity);
		}
	} else {
		XObj::DrawGroundShadow(opacity);
	}
}

// the mug casts a blob under itself scaled by its carry joint; on the koshi anims the shadow
// follows that joint instead
// NONMATCHING: only the string pool differs (top of the file); "koshi_model" is at +0xCF in
// retail's, at +0x1E9 in ours
void XObjChr::DrawGroundShadowAt(const Vec* origin, f32 opacity)
{
	if (gGame.mMotionControlCamera.GetMapDistance() < 1.0f) {
		return;
	}
	if (mStatus.mFlags & 4) {
		if (gGame.GetStatusFlags(0x0040000000000000ULL)) {
			mPlug.DrawGroundShadow(opacity);
		}
	} else {
		Vec position = GetJointWorldPos("second_null");
		if (mLift.mState != 0 && IsCarryingMug(&mLift)) {
			CVec jointScale;
			GetJointScale(FindResNode("carry_obj_nll"), &jointScale);
			u32 shadowSize = mAttr.mObjData != NULL ? mAttr.mObjData->mShadowSize : 0;
			Vec size       = mMoveScale * (f32)shadowSize + jointScale * 2.5f;
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
			gCustomShadow.Draw(position, size, (u32)(170.0f * opacity));
		} else {
			if ((u32)(GetAnimId() - 0x14D) <= 4) {
				position = GetJointWorldPos("koshi_model");
			}
			XObj::DrawGroundShadowAt(&position, opacity);
		}
	}
}

void XObjChr::vf1A8(f32)
{
}

// queues the models he wears on the scene root and steps the queued draws for the frame:
// himself, the suit he has on (suits 3 and 6 carry an extra part), and the popper mount
extern "C" void fn_800E7EA8(XObjChr* chr)
{
	gGame.mGs.mScene.mHead->PushBack(chr->mObject.m_pScnMdl);
	XObjDress* suit = &chr->mSuits.mObjects[chr->mSuits.mCurrent];
	if (suit->mStatus.mFlags & 1ULL) {
		gGame.mGs.mScene.mHead->PushBack(suit->mObject.m_pScnMdl);
		if (chr->mSuits.mCurrent == 3 || chr->mSuits.mCurrent == 6) {
			gGame.mGs.mScene.mHead->PushBack(chr->mSuits.mParts[chr->mSuits.mCurrent].mObject.m_pScnMdl);
		}
	}
	gGame.mGs.mScene.mHead->PushBack(chr->mPopperObj.mObject.m_pScnMdl);
	fn_802AEDA0(&gGame.mGs.mScene, 0);
}

// the eye camera setup: resets the aim state to his facing, and while he holds attachment 2
// (the eye camera) it queues the same worn models as fn_800E7EA8, steps the scene draws once,
// then drains the queue again
extern "C" void SetPlayerEyeCameraJointsHidden(XObjChr* player, BOOL hidden, f32 rotY, f32 unused)
{
	player->mEyeAim.mValue.Set(unused, rotY, 0.0f);
	player->mEyeAim.mTarget.Set(unused, rotY, 0.0f);
	player->mEyeAim.mSpeed.Set(0.0f, 0.0f, 0.0f);
	if (player->GetAttachment() == 2 && hidden) {
		gGame.mGs.mScene.mHead->PushBack(player->mObject.m_pScnMdl);
		XObjDress* suit = &player->mSuits.mObjects[player->mSuits.mCurrent];
		if (suit->mStatus.mFlags & 1ULL) {
			gGame.mGs.mScene.mHead->PushBack(suit->mObject.m_pScnMdl);
			if (player->mSuits.mCurrent == 3 || player->mSuits.mCurrent == 6) {
				gGame.mGs.mScene.mHead->PushBack(player->mSuits.mParts[player->mSuits.mCurrent].mObject.m_pScnMdl);
			}
		}
		gGame.mGs.mScene.mHead->PushBack(player->mPopperObj.mObject.m_pScnMdl);
		fn_802AEDA0(&gGame.mGs.mScene, 0);
		gGame.mGs.mScene.mHead->Clear();
	}
}

// swings the eye camera's aim at a new target: 3 degrees a frame on each axis,
// both angles wrapped into [0, 2pi) and the target swung round when the other way is shorter
extern "C" void fn_800E8140(XObjChr* player, f32 targetY, f32 targetX)
{
	player->mEyeAim.mTarget.y = targetY;
	player->mEyeAim.mSpeed.y  = DEG2RAD * 3;
	f32 curY                  = WrapAngle(player->mEyeAim.mValue.y);
	f32 tgtY                  = WrapAngle(player->mEyeAim.mTarget.y);
	player->mEyeAim.mValue.y  = curY;
	player->mEyeAim.mTarget.y = tgtY;
	if (tgtY != curY) {
		f32 diff = tgtY - curY;
		diff     = nw4r::math::FAbs(diff);
		if (diff >= TWO_PI) {
			diff -= TWO_PI;
		}
		if (diff > PI) {
			if (tgtY < curY) {
				player->mEyeAim.mTarget.y = TWO_PI + tgtY;
			} else {
				player->mEyeAim.mTarget.y = tgtY - TWO_PI;
			}
		}
	}
	player->mEyeAim.mTarget.x = targetX;
	player->mEyeAim.mSpeed.x  = DEG2RAD * 3;
	f32 curX                  = WrapAngle(player->mEyeAim.mValue.x);
	f32 tgtX                  = WrapAngle(player->mEyeAim.mTarget.x);
	player->mEyeAim.mValue.x  = curX;
	player->mEyeAim.mTarget.x = tgtX;
	if (tgtX != curX) {
		f32 diff = tgtX - curX;
		diff     = nw4r::math::FAbs(diff);
		if (diff >= TWO_PI) {
			diff -= TWO_PI;
		}
		if (diff > PI) {
			if (tgtX < curX) {
				player->mEyeAim.mTarget.x = TWO_PI + tgtX;
			} else {
				player->mEyeAim.mTarget.x = tgtX - TWO_PI;
			}
		}
	}
}

void XObjChr::SetBaseMtx(Mtx mtx)
{
	mBaseMtxPtr = mBaseMtx;
	PSMTXCopy(mtx, mBaseMtx);
	for (int i = 0; i < 9; i++) {
		mSuits.mObjects[i].SetBaseMtx(mtx);
	}
}

void XObjChr::ClearBaseMtx()
{
	mBaseMtxPtr = NULL;
	for (int i = 0; i < 9; i++) {
		mSuits.mObjects[i].ClearBaseMtx();
	}
}

// the count for an attachment id, -1 when it isn't in the list
// NONMATCHING: the inlined CanUseTool chains compute the flag without branches (see CanUseTool), and values
// sits in r29 where retail has r30 and vice versa
/**
 * @note Address: 0x800E84BC
 * @note Size: 0x5E4
 */
extern "C" s32 GetAttachmentCountById(AttachmentValues* values, s32 id)
{
	s32 index = values->Find(id);
	if (index >= 0) {
		UpdateAttachmentAvailability(values);
		return values->mEntries[index].mValue;
	}
	return -1;
}

// the marker over what chibi robo looks at, ported from the GameCube's
// DrawPlayerLookMarker; on the Wii _30 dims the marker to half and drops its
// glow, and it picks the second look texture, and the color fold is spelled
// out at each corner instead of once per quad
/**
 * @note Address: 0x800E8AA0
 * @note Size: 0x864
 */
extern "C" void DrawPlayerLookMarker(XObjChrLook* look)
{
	if (!gGame.mMotionControlCamera.IsAction(CAMACTION_SCROLL2) && look->mFade > 0.0f) {
		CTexObj tex;
		f32 scale = look->mFade + 0.5f * (f32)sin(PI * look->mFade);
		f32 alpha = look->_30 ? look->mFade : 0.5f * look->mFade;
		if (look->_30) {
			gGame.mTpl.mTex.Init(&gGame.mTpl.mPalette->descriptorArray[111], 0);
			tex = gGame.mTpl.mTex;
		} else {
			gGame.mTpl.mTex.Init(&gGame.mTpl.mPalette->descriptorArray[112], 0);
			tex = gGame.mTpl.mTex;
		}
		f32 width  = scale * GXGetTexObjWidth(&tex);
		f32 height = scale * GXGetTexObjHeight(&tex);
		Vec pos;
		look->mObject->ProjectOffsetToScreen(&look->mOffset, &pos.x, &pos.y, NULL, NULL);
		pos.x += width / 2.0f;
		pos.y -= height / 2.0f;
		pos.z = 0.0f;
		pos.y += 4.0f * (f32)sin(DEG2RAD * look->mPhase);

		gGame.mGs.mCurRenderState->SetZCompLoc(FALSE);
		gGame.mGs.mCurRenderState->SetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 0xFF);
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, GX_ALWAYS, FALSE);
		gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
		Vec rotation = { 0.0f, 0.0f, 0.0f };
		DrawGsTexturedQuad(&gGame.mGs, &tex, 0xFFFFFF00 | (u32)(255.0f * alpha), 0xFFFFFF00 | (u32)(255.0f * alpha),
		                   0xFFFFFF00 | (u32)(255.0f * alpha), 0xFFFFFF00 | (u32)(255.0f * alpha), pos.x, pos.y, pos.z, width, height,
		                   rotation.x, rotation.y, rotation.z);

		f32 glow = alpha * (look->_30 ? 0.5f + 0.5f * (f32)sin(PI * look->mPulse) : 0.5f);
		if (glow < 0.0f)
			glow = 0.0f;
		if (look->_30) {
			gGame.mGs.mCurRenderState->SetZMode(TRUE, GX_ALWAYS, TRUE);
			Vec maskRotation = { 0.0f, 0.0f, 0.0f };
			DrawGsTexturedQuad(&gGame.mGs, &tex, 0xFFFFFF01, 0xFFFFFF01, 0xFFFFFF01, 0xFFFFFF01, pos.x, pos.y, pos.z, 0.99f * width,
			                   0.99f * height, maskRotation.x, maskRotation.y, maskRotation.z);
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
			gGame.mGs.mCurRenderState->SetZMode(TRUE, GX_EQUAL, FALSE);
			gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
			Vec glowRotation = { 0.0f, 0.0f, 0.0f };
			DrawGsQuad(&gGame.mGs, 0xFFFFFF00 | (u32)(255.0f * glow), 0xFFFFFF00 | (u32)(255.0f * glow), 0xFFFFFF00 | (u32)(255.0f * glow),
			           0xFFFFFF00 | (u32)(255.0f * glow), pos.x, pos.y, pos.z, width, height, glowRotation.x, glowRotation.y,
			           glowRotation.z);
		}

		if (look->mMode >= 0) {
			gGame.mTpl.mTex.Init(&gGame.mTpl.mPalette->descriptorArray[look->mMode], 0);
			tex = gGame.mTpl.mTex;
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
			gGame.mGs.mCurRenderState->SetZMode(TRUE, GX_ALWAYS, FALSE);
			gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
			DrawGsTexturedQuad(&gGame.mGs, &tex, 0xFFFFFF00 | (u32)(255.0f * alpha), 0xFFFFFF00 | (u32)(255.0f * alpha),
			                   0xFFFFFF00 | (u32)(255.0f * alpha), 0xFFFFFF00 | (u32)(255.0f * alpha), pos.x, pos.y, pos.z, width, height,
			                   look->mTarget.x, look->mTarget.y, look->mTarget.z);
		}
		gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gGame.mGs.mCurRenderState->SetZMode(TRUE, GX_LEQUAL, FALSE);
		gGame.mGs.mCurRenderState->SetZCompLoc(TRUE);
	}
}

// OctaMenu::Open, ahead of the two menus that inline it; the Wii's head aim is the
// scene-camera record at XObjChr _987C (snapped to its neutral angle here,
// released in Select), not the GameCube's neck/head CJointRot pair
// NONMATCHING: register allocation in the head-aim block (mChr held in r7 vs
// retail's r6), the instruction stream is otherwise identical
/**
 * @note Address: 0x800E9304
 * @note Size: 0x2AC
 */
void OctaMenu::Open(s32 focus)
{
	if (mOpen == 0) {
		mOpeningHeading        = mChr->mMoveRotate.y;
		XObjScnCamInitRec* aim = &mChr->mHeadAimRecord;
		aim->mSnap[0] = aim->mSnap[1] = 1;
		aim->mTargetObject            = NULL;
		aim->mTarget.x                = NAN;
		aim->mCamera                  = NULL;
		aim->mPitch                   = 0.0f;
		aim->mYaw                     = 0.0f;
	}
	mOpen  = 1;
	mFocus = focus;
	if (mFocus != 0) {
		mGlow = 1.0f;
	}
	Vec offset = { 0.0f, 8.8f, 0.0f };
	mChr->ProjectOffsetToScreen(&offset, &mOpenScreenX, &mOpenScreenY, NULL, NULL);
	for (int i = 0; i < 8; i++) {
		mItems[i].mPulsePhase = DEG2RAD * (rand() % 360);
		mItems[i]._0C         = DEG2RAD * (rand() % 360);
		mItems[i].mScale      = mFocus != 0 ? 0.3f : 0.5f;
	}
	mCursorIndex = -1;
	mLabelLength = 0;
	for (int i = 0; i < (int)ARRAY_SIZE(mLabelChars); i++) {
		mLabelChars[i].mAngle0 = DEG2RAD * (rand() % 360);
		mLabelChars[i].mAngle1 = DEG2RAD * (rand() % 360);
	}
	mChr->SetAnim(17, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	mPointedItem = mPreviousPointedItem = -1;
}

// OctaMenu::Select, closes the ring and turns chibi robo back
/**
 * @note Address: 0x800E95B0
 * @note Size: 0x11C
 */
void OctaMenu::Select(s32 result)
{
	if (result > 0 && mFocus == 0)
		mOpen = -1;
	else
		mOpen = -2;
	mPendingFirstVisibleItem = -1;
	mFocus                   = 0;
	if (mChr->mTumble.mState == 0) {
		mChr->SetAnim(17, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		mChr->SetRotateY(mOpeningHeading, DEG2RAD * 12.0f);
		XObjScnCamInitRec* aim = &mChr->mHeadAimRecord;
		aim->mSnap[0] = aim->mSnap[1] = 2;
		aim->mTargetObject            = NULL;
		aim->mTarget.x                = NAN;
		aim->mCamera                  = NULL;
		aim->mPitch                   = NAN;
		aim->mYaw                     = NAN;
		aim->m_30                     = 0.0f;
		aim->m_2C                     = 0.0f;
		aim->mRotation.mTarget.x      = 0.0f;
		aim->mRotation.mTarget.y      = 0.0f;
		aim->mRotation.mTarget.z      = 0.0f;
	}
	mPointedItem = mPreviousPointedItem = -1;
}

// the head-aim yaw for the row menu's seven visible slots, degrees; the octa ring's
// per-slot aims keep the GameCube's gEquipmentHeadYaw/gEquipmentHeadPitch names and
// its cursor+1 indexing, the Wii retuned the pitch table's tail
f32 gEquipmentRowHeadYaw[7] = { -30, -20, -10, 0, 10, 20, 30 };
f32 gEquipmentHeadYaw[9]    = { 0, -20, 0, 20, 20, 20, 0, -20, -20 };
f32 gEquipmentHeadPitch[9]  = { -30, -20, -10, 0, 10, 0, -10, -3, -2 };

// HandleEquipmentRingInput, the GameCube's function of the same name: the remote's
// direction codes sit in the high word of the pad's u64 button fields, the GameCube
// pad's in the low. The row menu (type 3) scrolls its seven slots with the dpad, the
// octa ring maps a direction straight to a slot; where the GameCube turned the
// neck/head joints the Wii writes the head-aim record at XObjChr _987C.
// 1 picked an item, -1 closed the ring
// NONMATCHING: both reach the three aim tables from the file's .data base in r31, retail at
// +0x1A4C/0x1A68/0x1A8C, ours at +0x268/0x284/0x2A8 (our .data is 0x5FD bytes, retail's
// 0x2A40); the rest is register allocation and scheduling
/**
 * @note Address: 0x800E96CC
 * @note Size: 0x660
 */
extern "C" s32 HandleEquipmentRingInput(OctaMenu* menu, BOOL active)
{
	BOOL settled = menu->mOpen > 1 && (menu->mGlow == 0.0f || menu->mGlow == 1.0f);
	if (settled && menu->mPointedItem >= 0 && menu->mFocus != 0) {
		return 1;
	}
	if (menu->mOpen > 0 && menu->mFocus == 0) {
		s32 cursor;
		if (menu->mMenuType == 3) {
			if ((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)) {
				u64 dirs = active ? gWiiPointer.mRepeat & 0x0F000000001E0000 : 0;
				if (dirs & 0x0100000000020000) {
					if (--menu->mLastPointedItem < 0) {
						menu->mLastPointedItem = 6;
					}
					PlayWiiSoundEffect(&gGame.mSound, 0xF4, 1.0f, 0.0f);
				} else if (dirs & 0x0200000000040000) {
					if (++menu->mLastPointedItem >= 7) {
						menu->mLastPointedItem = 0;
					}
					PlayWiiSoundEffect(&gGame.mSound, 0xF4, 1.0f, 0.0f);
				}
			}
			if (menu->mFocus != 0) {
				cursor = menu->mCursorIndex = -1;
			} else {
				cursor = menu->mCursorIndex = (menu->mFirstVisibleItem + menu->mLastPointedItem) % 7;
			}
		} else {
			u64 dirs = active ? gWiiPointer.mButton & 0x0F000000001E0000 : 0;
			if (dirs == 0x120000 || dirs == 0x0900000000000000) {
				cursor = 0;
			} else if (dirs == 0x100000 || dirs == 0x0800000000000000) {
				cursor = 1;
			} else if (dirs == 0x140000 || dirs == 0x0A00000000000000) {
				cursor = 2;
			} else if (dirs == 0x040000 || dirs == 0x0200000000000000) {
				cursor = 3;
			} else if (dirs == 0x0C0000 || dirs == 0x0600000000000000) {
				cursor = 4;
			} else if (dirs == 0x080000 || dirs == 0x0400000000000000) {
				cursor = 5;
			} else if (dirs == 0x0A0000 || dirs == 0x0500000000000000) {
				cursor = 6;
			} else if (dirs == 0x020000 || dirs == 0x0100000000000000) {
				cursor = 7;
			} else {
				cursor = menu->mCursorIndex;
			}
		}
		XObjScnCamInitRec* aim = &menu->mChr->mHeadAimRecord;
		if (menu->mMenuType == 3) {
			if (__fpclassifyf(menu->mHeadTurn) == FP_NAN) {
				aim->mSnap[0] = aim->mSnap[1] = 1;
				aim->mTargetObject            = NULL;
				aim->mTarget.x                = NAN;
				aim->mCamera                  = NULL;
				aim->mPitch                   = DEG2RAD * (6.0f * (menu->mRowOffset * menu->mRowOffset * menu->mRowOffset));
				aim->mYaw                     = DEG2RAD * gEquipmentRowHeadYaw[menu->mLastPointedItem];
			} else {
				aim->mSnap[0] = aim->mSnap[1] = 1;
				aim->mTargetObject            = NULL;
				aim->mTarget.x                = NAN;
				aim->mCamera                  = NULL;
				aim->mPitch                   = menu->mHeadTurn;
				aim->mYaw                     = DEG2RAD * gEquipmentRowHeadYaw[menu->mLastPointedItem];
			}
		} else {
			if (__fpclassifyf(menu->mHeadTurn) == FP_NAN) {
				aim->mSnap[0] = aim->mSnap[1] = 1;
				aim->mTargetObject            = NULL;
				aim->mTarget.x                = NAN;
				aim->mCamera                  = NULL;
				aim->mPitch                   = DEG2RAD * gEquipmentHeadPitch[cursor + 1];
				aim->mYaw                     = DEG2RAD * gEquipmentHeadYaw[cursor + 1];
			} else {
				aim->mSnap[0] = aim->mSnap[1] = 1;
				aim->mTargetObject            = NULL;
				aim->mTarget.x                = NAN;
				aim->mCamera                  = NULL;
				aim->mPitch                   = menu->mHeadTurn;
				aim->mYaw                     = DEG2RAD * gEquipmentHeadYaw[cursor + 1];
			}
		}
		if (menu->mCursorIndex != cursor || (menu->mPointedItem >= 0 && menu->mPointedItem != menu->mPreviousPointedItem)) {
			PlayWiiSoundEffect(&gGame.mSound, 0xF4, 1.0f, 0.0f);
		}
		menu->mCursorIndex = cursor;
		if (active && menu->mFade >= 1.0f) {
			if (gWiiPointer.Check(1)) {
				if (menu->mPointedItem >= 0 || ((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid))) {
					if (menu->mCursorIndex < 0) {
						PlayWiiSoundEffect(&gGame.mSound, 0xF2, 1.0f, 0.0f);
					} else if (menu->mItems[menu->mCursorIndex].mAvailable == 0) {
						PlayWiiSoundEffect(&gGame.mSound, 0xF2, 1.0f, 0.0f);
					} else {
						menu->ConfirmSelection();
						XActPopper* popper = &menu->mChr->mPopper;
						for (s32 i = 0; i < 10; i++) {
							ResetPopperShot(&popper->mShots.mShot[i]);
						}
						return 1;
					}
				}
			} else if (gWiiPointer.Check(2) || gWiiPointer.Check(0x100)) {
				return -1;
			}
		}
	}
	return 0;
}

// nothing to decide on the base menu
void OctaMenu::ConfirmSelection()
{
}

extern "C" {
extern s32 gRingScreenWidth;
extern s32 gRingScreenHeight;
}

// The item position follows the GameCube ring drawing code (originX + 68 * (scale * slotX)).
BOOL OctaMenu::UpdatePointedItem(BOOL enabled)
{
	if (mMenuType == 3) {
		mPreviousPointedItem = mPointedItem;
		if (enabled) {
			CPadAct* pad = &gWiiPointer;
			if (pad->mPointerValid) {
				for (s32 i = 0; i < 8; ++i) {
					f32 originX = gRingScreenWidth / 2;
					f32 originY = gRingScreenHeight / 2 - 12;
					f32 slotX   = mItems[i].mSlotOffset;
					f32 slotY   = mRowOffset + mItems[i].mRowOffset;
					f32 scale   = 1.1f;
					f32 x, y;
					y            = originY + 68.0f * (slotY * scale);
					x            = originX + 68.0f * (slotX * scale);
					s32 relative = i - mFirstVisibleItem;
					if (relative < 0)
						relative += 7;
					f32 pulse = mItems[i].mScale * (f32)sin(1.5707964f * mFade);
					f32 size  = 150.0f * (1.2f * pulse);
					if (pad->mPointer.x >= x - size / 2 && pad->mPointer.x <= x + size / 2 && pad->mPointer.y >= y - size / 2
					    && pad->mPointer.y <= y + size / 2) {
						if (relative != mLastPointedItem) {
							mLastPointedItem = relative;
							PlayWiiSoundEffect(&gGame.mSound, 244, 1.0f, 0.0f);
						}
						mPointedItem = relative;
						return TRUE;
					}
				}
			} else if ((gGame.mMenuControls & 2) && (gGame.mMenuControls & 1) && pad->mPointerChanged) {
				PlayWiiSoundEffect(&gGame.mSound, 244, 1.0f, 0.0f);
			}
		}
		mPointedItem = -1;
	}
	return FALSE;
}

// The ring menus, from 0x800E9FC4 on. The GameCube keeps them in obja_chr.cpp as well; here the
// refresh rate is gRefreshRate instead of the IDLE_SECOND constant and the pointer input is the
// Wii Remote's.

static inline void RaiseRingValue(f32& value, f32 target, f32 rate, u32 frames)
{
	const f32 next = value + rate * frames;
	value          = next;
	if (next >= target)
		value = target;
}

static inline void LowerRingValue(f32& value, f32 target, f32 rate, u32 frames)
{
	const f32 next = value - rate * frames;
	value          = next;
	if (next <= target)
		value = target;
}

static inline void ApproachItemScale(f32& value, f32 target, f32 step)
{
	if (value < target) {
		if ((value += step) > target)
			value = target;
	} else if (value > target) {
		if ((value -= step) < target)
			value = target;
	}
}

static inline void AddPulse(s32& red, s32& green, s32& blue, const OctaMenu* menu, s32 index)
{
	s32 pulse = static_cast<s32>(25.0f * static_cast<f32>(sin(1.2f * menu->mItems[index].mPulsePhase)) + 25.0f);
	red += pulse;
	green += pulse;
	blue += pulse;
}

// the ring's fade, glow, item and label animation each frame; the Wii reads the refresh
// rate out of gRefreshRate where the GameCube had the IDLE_SECOND constant
/**
 * @note Address: 0x800E9FC4
 * @note Size: 0x974
 */
// NONMATCHING: register allocation: the highlight loop keeps its converted frames and the 1.0
// constant in f4/f5, retail swaps them
extern "C" void UpdateEquipmentRingAnimation(OctaMenu* ring, u32 frames)
{
	if (ring->mFocus != 0) {
		if (ring->mMenuType == 3) {
			if (ring->mFade < 1.0f)
				RaiseRingValue(ring->mFade, 1.0f, 1.0f / (0.18f * gRefreshRate), frames);
			else if (ring->mFade > 1.0f)
				LowerRingValue(ring->mFade, 1.0f, 1.0f / (0.18f * gRefreshRate), frames);
		} else {
			if (ring->mFade < 0.7f)
				RaiseRingValue(ring->mFade, 0.7f, 1.0f / (0.25f * gRefreshRate), frames);
			else if (ring->mFade > 0.7f)
				LowerRingValue(ring->mFade, 0.7f, 1.0f / (0.25f * gRefreshRate), frames);
		}
		if (ring->mGlow < 1.0f) {
			if (ring->mMenuType == 3)
				ring->mGlow = 1.0f;
			else
				RaiseRingValue(ring->mGlow, 1.0f, 1.0f / (0.35f * gRefreshRate), frames);
		}
	} else {
		if (ring->mOpen > 0) {
			if (ring->mFade < 1.0f)
				RaiseRingValue(ring->mFade, 1.0f, 1.0f / (0.18f * gRefreshRate), frames);
		} else if (ring->mOpen < 0) {
			if (ring->mFade > 0.0f) {
				if (ring->mMenuType == 3)
					LowerRingValue(ring->mFade, 0.0f, 1.0f / (0.18f * gRefreshRate), frames);
				else
					LowerRingValue(ring->mFade, 0.0f, 1.0f / (0.25f * gRefreshRate), frames);
			}
			if (ring->mFade == 0.0f)
				ring->FinishClose();
		}
		if (ring->mGlow > 0.0f) {
			if (ring->mMenuType == 3)
				ring->mGlow = 0.0f;
			else
				LowerRingValue(ring->mGlow, 0.0f, 1.0f / (0.35f * gRefreshRate), frames);
		}
	}
	if (ring->mFade > 0.0f) {
		for (s32 i = 0; i < 8; ++i) {
			if (ring->mFocus != 0) {
				if (ring->mMenuType == 3)
					ApproachItemScale(ring->mItems[i].mScale, 0.4f, 0.02f * frames);
				else
					ApproachItemScale(ring->mItems[i].mScale, 0.3f, 0.01f * frames);
			} else {
				ring->mItems[i].mPulsePhase += (DEG2RAD * 8.0f) * frames;
				ring->mItems[i]._0C += (DEG2RAD * 3.0f) * frames;
				if (ring->mMenuType == 3) {
					if (i == ring->mCursorIndex)
						ring->mItems[i].mScale = 0.5f;
					else
						ring->mItems[i].mScale = 0.4f;
				} else if (i == ring->mCursorIndex)
					ApproachItemScale(ring->mItems[i].mScale, 0.7f, 0.03f * frames);
				else
					ApproachItemScale(ring->mItems[i].mScale, 0.5f, 0.02f * frames);
			}
		}
		if ((ring->mPhase += (1.0f / (0.3f * gRefreshRate)) * frames) >= 2.0f)
			ring->mPhase = fmod(ring->mPhase, 2.0);
	}
	if (ring->mFade > 0.0f) {
		for (s32 i = 0; i < (s32)ARRAY_SIZE(ring->mLabelChars); ++i) {
			ring->mLabelChars[i].mAngle0 += (DEG2RAD * 5.0f) * frames;
			ring->mLabelChars[i].mAngle1 += (DEG2RAD * 3.0f) * frames;
		}
	}
	if (ring->mOpen > 0) {
		ring->mOpen = 2;
		if (ring->mFade >= 0.5f) {
			for (s32 i = 0; i < 8; ++i) {
				if (i == ring->mCursorIndex)
					RaiseRingValue(ring->mItems[i].mHighlight, 1.0f, 1.0f / (0.2f * gRefreshRate), frames);
				else if (ring->mMenuType == 3)
					ring->mItems[i].mHighlight = 0.0f;
				else
					LowerRingValue(ring->mItems[i].mHighlight, 0.0f, 1.0f / (0.25f * gRefreshRate), frames);
			}
		}
	} else if (ring->mOpen < 0) {
		for (s32 i = 0; i < 8; ++i)
			LowerRingValue(ring->mItems[i].mHighlight, 0.0f, 1.0f / (0.25f * gRefreshRate), frames);
	}
}

// marks the ring closed once its fade reached 0
/**
 * @note Address: 0x800EA938
 * @note Size: 0xC
 */
void OctaMenu::FinishClose()
{
	mOpen = 0;
}

// the item's color, pulsing while selected
/**
 * @note Address: 0x800EA944
 * @note Size: 0x144
 */
// NONMATCHING: retail works the pulse's sine out once per channel (0x800EA9E4-0x800EAA3C), as GameCube
// retail does (0x8009B084-0x8009B0DC)
u32 OctaMenu::GetItemColor(s32 index)
{
	s32 red, green, blue;
	if (mItems[index].mAvailable == 0) {
		blue  = 32;
		green = 32;
		red   = 32;
	} else if (mMenuType == 3) {
		red   = 50;
		green = 50;
		blue  = 200;
	} else if (index == mCursorIndex) {
		red   = 200;
		green = 100;
		blue  = 100;
	} else {
		red   = 50;
		green = 50;
		blue  = 200;
	}
	if (index == mCursorIndex)
		AddPulse(red, green, blue, this, index);
	return ((u32)red << 24) | ((u8)green << 16) | ((u8)blue << 8);
}

// the Wii sizes the ring to the framebuffer: the first-person center is the
// pointer's screen, the row menu's the ring's own screen rectangle
extern s32 gPointerScreenWidth;
extern s32 gScreenSafeBottom;

// NONMATCHING: the row table and the icon size cache trail gPointParticlePool in retail's .bss
// (pool + 0x3F38/0x3F58/0x3F78); this file declares the pool, the slots and the suit-change
// trail extern, so ours sit at +0x18/0x38/0x58 of its .bss
static f32 gEquipmentRowY[8];
static f32 gEquipmentIconWidth[8];
static f32 gEquipmentIconHeight[8];

static const f32 gEquipmentRowX[8]     = { -3, -2, -1, 0, 1, 2, 3, 4 };
static const f32 gEquipmentRingY[8]    = { -1, -1, -1, 0, 1, 1, 1, 0 };
static const f32 gEquipmentRingX[8]    = { -1, 0, 1, 1, 1, 0, -1, -1 };
static const f32 kEquipmentOutlineX[4] = { -1, 1, 1, -1 };
static const f32 kEquipmentOutlineY[4] = { -1, -1, 1, 1 };

static inline CTexObj& RingTexture(OctaMenu* menu, s32 index)
{
	s32 id = menu->GetItemIconTextureIndex(index);
	gGame.mTpl.mTex.Init(&gGame.mTpl.mPalette->descriptorArray[id], 0);
	return gGame.mTpl.mTex;
}

// the Wii's text is Japanese with the language setting at 0
static inline bool HelpTextIsJapanese()
{
	return gGame.mLanguage == 0;
}

static inline void DrawRingBandLines(f32 x0, f32 x1, f32 x2, f32 x3, f32 y0, f32 y1, u32 ink)
{
	DrawGsLineSegment(&gGame.mGs, NULL, x1, y0, 0, ink, x2, y1, 0, ink);
	DrawGsLineSegment(&gGame.mGs, NULL, x0, y0, 0, 0xffffff00, x1, y1, 0, ink);
	DrawGsLineSegment(&gGame.mGs, NULL, x2, y0, 0, ink, x3, y1, 0, 0xffffff00);
}

static inline bool IsRingStickActive()
{
	return (gGame.mMenuControls & 2) && !((gGame.mMenuControls & 1) && gWiiPointer.mPointerValid);
}

static inline bool IsRingCursorShown(OctaMenu* menu)
{
	return (menu->mLastPointedItem >= 0 || gGame.mEvt.mData.mScript != NULL) || IsRingStickActive();
}

static inline void DrawRingQuad(CGs& gs, CTexObj& tex, u32 color, f32 x, f32 y, f32 z, f32 w, f32 h, f32 rotZ = 0, f32 rotY = 0)
{
	DrawGsTexturedQuad(&gs, &tex, color, color, color, color, x, y, z, w, h, 0, rotY, rotZ);
}

// NONMATCHING: the three .bss scratch arrays and the constant tables sit elsewhere (retail: .bss
// +0x3F38/0x3F58/0x3F78 behind gPointParticlePool, the tables in .data from +0x1AB0; ours: .bss
// +0x18/0x38/0x58, the tables in .rodata), and the icon/label loops' register allocation and
// scheduling run long. One icon color is still converted per corner instead of once;
// retail also reads mLastPointedItem for the cursor slot and gWiiPointer inside the
// icon loop -- their exact expressions are not recovered yet
/**
 * @note Address: 0x800EAA88
 * @note Size: 0x2040
 */
extern "C" void DrawEquipmentRing(OctaMenu* menu)
{
	if (!(menu->mFade > 0))
		return;
	f32 originX, originY;
	f32 slotY[8], slotX[8];
	// in first person the ring sits below the screen center
	if (gGame.GetStatusFlags(0x100)) {
		originX = gPointerScreenWidth / 2;
		originY = gScreenSafeBottom - 0x8e;
	} else if (menu->mMenuType == 3) {
		originX = gRingScreenWidth / 2;
		originY = gRingScreenHeight / 2 - 0xC;
	} else {
		Vec offset = { 0, 8.8f, 0 };
		menu->mChr->ProjectOffsetToScreen(&offset, &originX, &originY, 0, NULL);
	}
	f32 fade = menu->mFade;
	f32 scale;
	// menu type 3 puts the items in a row that scrolls sideways, type 0 on a square, the others on a circle
	if (menu->mMenuType == 3) {
		for (s32 i = 0; i < 8; ++i) {
			s32 slot = i - menu->mFirstVisibleItem;
			if (slot < 0)
				slot += 7;
			slotY[i]                          = menu->mRowOffset + gEquipmentRowY[slot];
			menu->mItems[i].mTargetSlotOffset = menu->mFade * gEquipmentRowX[slot];
			if (menu->mFade < 1.f) {
				menu->mItems[i].mSlotOffset = menu->mItems[i].mTargetSlotOffset;
			} else {
				if (menu->mItems[i].mSlotOffset < 0 && menu->mItems[i].mTargetSlotOffset == 3)
					menu->mItems[i].mSlotOffset = 4;
				else if (menu->mItems[i].mSlotOffset > 0 && menu->mItems[i].mTargetSlotOffset == -3)
					menu->mItems[i].mSlotOffset = -4;
				f32 step = menu->mItems[i].mTargetSlotOffset - menu->mItems[i].mSlotOffset;
				if (step > 1) {
					step                        = 1;
					menu->mItems[i].mSlotOffset = menu->mItems[i].mTargetSlotOffset - 1;
				}
				if (step < -1) {
					step                        = -1;
					menu->mItems[i].mSlotOffset = menu->mItems[i].mTargetSlotOffset + 1;
				}
				menu->mItems[i].mSlotOffset += .4f * step;
			}
			slotX[i] = menu->mItems[i].mSlotOffset;
		}
		scale = 1.1f;
	} else if (menu->mMenuType == 0) {
		for (int i = 0; i < 8; ++i) {
			slotY[i] = gEquipmentRingY[i];
			slotX[i] = gEquipmentRingX[i];
		}
		scale = 1.1f;
	} else {
		for (s32 j = -1, i = 0; i < 8; ++j, ++i) {
			slotY[i] = -1.f * std::cosf((PI / 4.f) * j);
			slotX[i] = std::sinf((PI / 4.f) * j);
		}
		scale = 1.35f;
	}

	for (s32 i = 0; i < 8; ++i) {
		CTexObj tex = RingTexture(menu, i);
		u16 w = GXGetTexObjWidth(&tex), h = GXGetTexObjHeight(&tex);
		gEquipmentIconWidth[i]  = 100.f;
		gEquipmentIconHeight[i] = 100.f * ((f32)h / w);
	}
	f32 spread = menu->mGlow > .5f ? 0 : 100;
	s32 count  = menu->mMenuType == 3 ? 7 : 8;
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gGame.mGs.mCurRenderState->SetLineWidth(12, (GXTexOffset)5);
	gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
	if (menu->mMenuType == 3) {
		s32 start = menu->mFirstVisibleItem, last = (start + 6) % 7;
		f32 itemSize = menu->mItems[start].mScale * std::sinf((PI * .5f) * fade);
		if (itemSize > .4f)
			itemSize = .4f;
		f32 radius = 60.f + 20.f * itemSize;
		f32 y0     = originY + (scale * slotY[start]) * radius;
		f32 left   = originX + (-3.f * scale) * radius;
		f32 y1     = originY + (scale * slotY[last]) * radius;
		f32 right  = originX + (3.f * scale) * radius;
		f32 half   = .7f * (itemSize * gEquipmentIconHeight[start]);

		f32 labelY    = y0 + 24.f;
		u32 fill      = (u32)(128.f * fade);
		f32 highlight = 0;
		for (s32 i = 0; i < count; ++i) {
			if (menu->mItems[i].mHighlight > highlight)
				highlight = menu->mItems[i].mHighlight;
		}
		// The vertex buffer also contains the strip below the icons for their labels.
		u32 labelAlpha      = (u32)(128.f * highlight);
		u32 clear           = 0;
		PrimVertex band[24] = { { (Vec) { ((left - half) - 2.f * half), (y0 - half), 0 }, clear },
			                    { (Vec) { (left - half), (y0 - half), 0 }, fill },
			                    { (Vec) { (left - half), (y0 + half), 0 }, fill },
			                    { (Vec) { ((left - half) - 2.f * half), (y0 + half), 0 }, clear },
			                    { (Vec) { (left - half), (y0 - half), 0 }, fill },
			                    { (Vec) { (right + half), (y0 - half), 0 }, fill },
			                    { (Vec) { (right + half), (y0 + half), 0 }, fill },
			                    { (Vec) { (left - half), (y0 + half), 0 }, fill },
			                    { (Vec) { (right + half), (y0 - half), 0 }, fill },
			                    { (Vec) { ((right + half) + 2.f * half), (y0 - half), 0 }, clear },
			                    { (Vec) { ((right + half) + 2.f * half), (y0 + half), 0 }, clear },
			                    { (Vec) { (right + half), (y0 + half), 0 }, fill },
			                    { (Vec) { ((left - half) - 2.f * half), labelY, 0 }, clear },
			                    { (Vec) { (left - half), labelY, 0 }, labelAlpha },
			                    { (Vec) { (left - half), labelY + half, 0 }, labelAlpha },
			                    { (Vec) { ((left - half) - 2.f * half), labelY + half, 0 }, clear },
			                    { (Vec) { (left - half), labelY, 0 }, labelAlpha },
			                    { (Vec) { (right + half), labelY, 0 }, labelAlpha },
			                    { (Vec) { (right + half), labelY + half, 0 }, labelAlpha },
			                    { (Vec) { (left - half), labelY + half, 0 }, labelAlpha },
			                    { (Vec) { (right + half), labelY, 0 }, labelAlpha },
			                    { (Vec) { ((right + half) + 2.f * half), labelY, 0 }, clear },
			                    { (Vec) { ((right + half) + 2.f * half), labelY + half, 0 }, clear },
			                    { (Vec) { (right + half), labelY + half, 0 }, labelAlpha } };
		DrawGsTriangleVertices(&gGame.mGs, GX_TRIANGLEFAN, gGame.mGs.mCamera->mViewMtx, band, 4);
		DrawGsTriangleVertices(&gGame.mGs, GX_TRIANGLEFAN, gGame.mGs.mCamera->mViewMtx, band + 4, 4);
		DrawGsTriangleVertices(&gGame.mGs, GX_TRIANGLEFAN, gGame.mGs.mCamera->mViewMtx, band + 8, 4);
		DrawRingBandLines((left - half) - 2.f * half, left - half, right + half, (right + half) + 2.f * half, y0 - half, y1 - half,
		                  0xffffff00 | (u32)(255.f * fade));
		DrawRingBandLines((left - half) - 2.f * half, left - half, right + half, (right + half) + 2.f * half, y0 + half, y1 + half,
		                  0xffffff00 | (u32)(255.f * fade));
	}
	CTexObj background = RingTexture(menu, -1);
	for (s32 i = 0; i < count; ++i) {
		CTexObj tex = RingTexture(menu, i);
		f32 width = gEquipmentIconWidth[i], height = gEquipmentIconHeight[i];
		std::sinf(menu->mItems[i].mPulsePhase);
		std::sinf(menu->mItems[i]._0C);
		std::sinf(.5f * menu->mItems[i]._0C);
		std::sinf(.7f * menu->mItems[i]._0C);
		f32 pulse;
		if (menu->mMenuType == 3)
			pulse = menu->mItems[i].mScale * std::sinf((PI * .5f) * fade);
		else
			pulse = menu->mItems[i].mScale * std::sinf(2.0943952f * fade);
		f32 x, y;

		if (menu->mMenuType == 3) {
			y        = originY + 68.f * (scale * slotY[i]);
			x        = originX + 68.f * (scale * slotX[i]);
			s32 slot = i - menu->mFirstVisibleItem;
			if (slot < 0)
				slot += 7;
			if (slot == menu->mLastPointedItem) {
				menu->mCursorY = y;
				menu->mCursorX = menu->mFade < 1.f ? x : (f32)(gRingScreenWidth / 2);
			}
		} else {
			f32 radius = 60.f + 20.f * menu->mItems[i].mScale;
			y          = 10.f + ((originY + fade * (radius * (scale * slotY[i]))) - (.5f * width) * .5f);
			x          = originX + fade * (radius * (scale * slotX[i]));
		}
		if (menu->mFocus && menu->mMenuType != 3) {
			if (menu->mMenuType == 0) {
				y += 80.f * (slotY[i] * std::sinf(PI * menu->mGlow));
				x += 80.f * (slotX[i] * std::sinf(PI * menu->mGlow));
			} else {
				y += spread * (slotY[i] * std::sinf(PI * menu->mGlow));
				x += spread * (slotX[i] * std::sinf(PI * menu->mGlow));
			}
		}
		f32 slot = menu->mItems[i].mSlotOffset;
		f32 alpha;
		if (slot >= 3.02f)
			alpha = nw4r::math::FAbs(4.f - slot);
		else if (slot <= -3.02f)
			alpha = nw4r::math::FAbs(4.f + slot);
		else
			alpha = 1.f;
		menu->GetItemColor(i);
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		f32 iconAlpha = alpha;
		if (menu->IsItemEquipped(i))
			iconAlpha = alpha * .25f;
		u32 color = 0xffffff00 | (u32)(255.f * alpha);
		f32 size  = 1.2f * pulse;
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
		gGame.mGs.mCurRenderState->SetZCompLoc(GX_FALSE);
		gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
		DrawRingQuad(gGame.mGs, background, color, x, y, 0, width * size, height * size);
		u32 iconColor = 0xffffff00 | (u32)(255.f * iconAlpha);
		DrawRingQuad(gGame.mGs, tex, iconColor, x, y, 0, width * size, height * size);
		gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
		gGame.mGs.mCurRenderState->SetZCompLoc(GX_TRUE);
		if (i == menu->mCursorIndex && IsRingCursorShown(menu)) {
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
			gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_EQUAL, GX_FALSE);
			f32 glow = fade * (.2f * std::sinf(PI * menu->mPhase) + .2f);
			if (glow < 0)
				glow = 0;
			DrawGsQuad(&gGame.mGs, 0xffffff00 | (u32)(255.f * glow), 0xffffff00 | (u32)(255.f * glow), 0xffffff00 | (u32)(255.f * glow),
			           0xffffff00 | (u32)(255.f * glow), x, y, 0, width * size, height * size, 0, 0, 0);
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
			gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
		}
		// an item scrolling off one end of the row also shows at the other end
		if (menu->mMenuType == 3 && (menu->mItems[i].mSlotOffset >= 3.02f || menu->mItems[i].mSlotOffset <= -3.02f)) {
			f32 span = 7.f * scale;
			if (menu->mItems[i].mSlotOffset >= 3.02f) {
				x     = x - span * (20.f * menu->mItems[i].mScale + 60.f);
				alpha = nw4r::math::FAbs(menu->mItems[i].mSlotOffset - 3.f);
			} else if (menu->mItems[i].mSlotOffset <= -3.02f) {
				x     = x + span * (20.f * menu->mItems[i].mScale + 60.f);
				alpha = nw4r::math::FAbs(3.f + menu->mItems[i].mSlotOffset);
			} else {
				alpha = 1.f;
			}
			menu->GetItemColor(i);
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
			u32 wrapColor = 0xffffff00 | (u32)((255.f * fade) * alpha);
			gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
			gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
			DrawRingQuad(gGame.mGs, background, wrapColor, x, y, 0, size * width, size * height);
			DrawRingQuad(gGame.mGs, tex, wrapColor, x, y, 0, size * width, size * height);
			gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
		}
	}
	gGame.mGs.mCurRenderState->SetCullMode(GX_CULL_BACK);
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	SetGsChannelEnabled(&gGame.mGs, 0, 0);
	gGame.mGs.mCurRenderState->SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
	f32 zero = 0.0f;
	for (s32 i = 0; i < count; ++i) {
		OctaMenuItem& item = menu->mItems[i];
		if (item.mHighlight == zero)
			continue;
		f32 width = gEquipmentIconWidth[i];
		std::sinf(2.0943952f * fade);
		f32 x, y;
		if (menu->mMenuType == 3) {
			y = originY + 68.f * (scale * slotY[i]);
			x = originX + 68.f * (scale * slotX[i]);
		} else {
			f32 radius = 60.f + 20.f * item.mScale;
			y          = 10.f + ((originY + fade * (radius * (scale * slotY[i]))) - (.5f * width) * .5f);
			x          = originX + fade * (radius * (scale * slotX[i]));
		}
		f32 highlight      = IsRingCursorShown(menu) ? item.mHighlight : 0.5f * item.mHighlight;
		const char* source = menu->GetItemLabel(i);
		char label[128];
		strcpy(label, source);
		MeasureGameTextWidth(&gGame.mGs, label, TRUE, 22.f);
		f32 baseline = 52.f + y;
		f32 tileSize = 30.f;
		f32 spacing  = tileSize;
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
		gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
		CTexObj tile       = RingTexture(menu, -2);
		menu->mLabelLength = 0;
		const char* p      = label;
		for (s32 k = 0; k < (s32)ARRAY_SIZE(menu->mLabelChars) && *p; ++k, ++p) {
			menu->mLabelChars[k].mText = p;
			++menu->mLabelLength;
			if (HelpTextIsJapanese() && (IsSjisLead((u8)*p) & 1))
				++p;
		}
		f32 halfSpacing = 0.5f * spacing;
		for (s32 k = 0; k < menu->mLabelLength; ++k) {
			MenuHelpChar& ch = menu->mLabelChars[k];

			if (!HelpTextIsJapanese() && strncmp(ch.mText, " ", 1) == 0)
				continue;
			CFont font;
			s32 width;
			CTexObj glyph = *GetFontGlyphTexture(&font, ch.mText, 0, &width);
			f32 bob       = 2.f * std::sinf(ch.mAngle0);
			f32 spin      = std::sinf(.7f * ch.mAngle1);
			f32 glow      = std::sinf(PI * highlight);
			f32 wave      = std::sinf((PI * .5f) * highlight);
			f32 cy        = baseline + bob;
			f32 scale     = .2f * glow + wave;
			f32 cx        = halfSpacing + (k * spacing + (x - (menu->mLabelLength * spacing) / 2.f));
			f32 rotation  = -(DEG2RAD * (10.f * spin));

			u32 tileColor = 0xffffff00 | (u32)(255.f * highlight);
			DrawRingQuad(gGame.mGs, tile, tileColor, cx, cy, 1, tileSize * scale, tileSize * scale, rotation, -zero);
			f32 glyphSize  = tileSize * (.8f * scale);
			f32 glyphWidth = (width / 24.0f) * glyphSize;
			f32 padding    = glyphSize - glyphWidth;

			u32 outlineColor = (u32)(255.f * highlight);
			for (s32 j = 0; j < 4; ++j)
				DrawRingQuad(gGame.mGs, glyph, outlineColor, padding / 2.0f + (cx + kEquipmentOutlineX[j]),
				             bob + (baseline + kEquipmentOutlineY[j]), 1, glyphSize, glyphSize, rotation, -zero);
			u32 glyphColor = 0xfffffb00 | (u32)(255.f * highlight);
			DrawRingQuad(gGame.mGs, glyph, glyphColor, padding / 2.0f + cx, cy, 1, glyphSize, glyphSize, rotation, -zero);
		}
		gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
	}
	gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
}

/**
 * @note Address: 0x800ECAC8
 * @note Size: 0x8
 */
s32 OctaMenu::GetItemIconTextureIndex(s32 index)
{
	return 0;
}

// the base menu equips nothing
/**
 * @note Address: 0x800ECAD0
 * @note Size: 0x8
 */
BOOL OctaMenu::IsItemEquipped(s32 index)
{
	return 0;
}

// the base menu has no labels; the Wii keeps an empty buffer where the GameCube returned "":
// retail reads lbl_805A1108, eight zero bytes in writable .sdata, not the unit's pooled strings
/**
 * @note Address: 0x800ECAD8
 * @note Size: 0x8
 */
const char* OctaMenu::GetItemLabel(s32 index)
{
	static char sLabel[8] = "";
	return sLabel;
}

// how many of an attachment chibi robo has, the GameCube's helper of the same
// name; on the Wii the availability refresh is inlined in the count lookup
static inline s32 GetPlayerAttachmentCount(XObjChr* player, s32 type)
{
	s32 index = player->mAttachments.Find(type);
	if (index >= 0) {
		UpdateAttachmentAvailability(&player->mAttachments);
		return player->mAttachments.mEntries[index].mValue;
	}
	return -1;
}

// AtcMenu::Open, OctaMenu's plus the item counts. The row menu's start item is
// not scrolled to on the Wii, the equipped one's row slot goes to
// mLastPointedItem instead, pending or found; the keep flag clears on the way out
/**
 * @note Address: 0x800ECAE0
 * @note Size: 0x8D8
 */
// NONMATCHING: the inlined CanUseTool chains compute the flag without branches (see CanUseTool); retail keeps
// that flag in r26 and the slot-8 FALSE constant in r21, we put them in r21/r22 and shift this/focus/i/item one
// register up
void AtcMenu::Open(s32 focus)
{
	for (s32 i = 0; i < 8; ++i) {
		if (mMenuType == 2)
			mItems[i].mAvailable = 1;
		else
			mItems[i].mAvailable = GetPlayerAttachmentCount(mChr, mItems[i].mType);
	}
	OctaMenu::Open(focus);
	if (mMenuType == 3) {
		if (mPendingFirstVisibleItem >= 0) {
			mLastPointedItem = mPendingFirstVisibleItem - 1;
			if (mLastPointedItem < 0)
				mLastPointedItem += 7;
			mPendingFirstVisibleItem = -1;
		} else if (mChr->GetAttachment() != 0 && !mKeepPointedItemOnOpen) {
			for (s32 i = 0; i < 8; ++i) {
				if (mItems[i].mType == mChr->GetAttachment()) {
					mLastPointedItem = i - mFirstVisibleItem;
					if (mLastPointedItem < 0)
						mLastPointedItem += 7;
				}
			}
		}
	}
	mKeepPointedItemOnOpen = 0;
}

// the GameCube's AtcMenu::ConfirmSelection (obja_chr.cpp) plus the eye lens reset when the
// eye attachment is picked.
void AtcMenu::ConfirmSelection()
{
	XObjChr* player = reinterpret_cast<XObjChr*>(mChr);
	s32 current     = player->GetAttachment();
	s32 type        = mItems[mCursorIndex].mType;
	if (type == current) {
		if (player->mAttachment != 0) {
			player->mAttachmentRequest = 0;
			player->mAttachmentStep    = 0;
		}
	} else {
		if (type != player->mAttachment) {
			player->mAttachmentRequest = type;
			player->mAttachmentStep    = 0;
		}
		if (mItems[mCursorIndex].mType == 2) {
			gGame.mRoboeyes.ResetLensState(430.0f, 400.0f);
		}
	}
}

// the Wii ring-menu methods and helpers that follow the GameCube's obja_chr.cpp
// menu section: the AtcMenu/DrsMenu vtable methods, the costume ring's init and
// open, closing the pair, and the OX menu's confirm

/**
 * @note Address: 0x800ED45C
 * @note Size: 0x38
 */
BOOL AtcMenu::IsItemEquipped(s32 index)
{
	return mItems[index].mType == mChr->GetAttachment();
}

/**
 * @note Address: 0x800ED494
 * @note Size: 0xAC
 */
s32 AtcMenu::GetItemIconTextureIndex(s32 index)
{
	s32 icons[] = { 127, 91, 92, 93, 94, 96, 95, 97, 127 };
	if (index == -1) {
		return 0x6A;
	}
	if (index == -2) {
		return 0x6C;
	}
	if (mItems[index].mAvailable > 0) {
		return icons[mItems[index].mType];
	}
	return 0x69;
}

// NONMATCHING: the request<0 && lift-state gate stays in cr0 where
// retail keeps it in cr1 for the inlined GetAttachment select below it
/**
 * @note Address: 0x800ED540
 * @note Size: 0xA8
 */
const char* AtcMenu::GetItemLabel(s32 index)
{
	static const char* sLabel = "";
	if (mItems[index].mAvailable > 0) {
		XObjChr* player = mChr;
		if (player->mAttachmentRequest < 0 && player->mLift.mState != 21 && player->mLift.mState != 22 && player->mLift.mState != 23) {
			if (mItems[index].mType == player->GetAttachment()) {
				sLabel = GetLocalizedInterfaceText(13);
			} else {
				sLabel = (const char*)GetAttachmentName(mItems[index].mType);
			}
		}
	} else {
		sLabel = GetLocalizedInterfaceText(15);
	}
	return sLabel;
}

// NONMATCHING: retail reloads mChr per GetAttachment site, so there is no player local;
// what differs is callee-save coloring (r28/r30 for the colors) and
// the prologue's stw/lwz interleave
/**
 * @note Address: 0x800ED5E8
 * @note Size: 0x1F8
 */
// NONMATCHING: as OctaMenu::GetItemColor, retail has a sine per channel
u32 AtcMenu::GetItemColor(s32 index)
{
	s32 red, green, blue;
	if (mItems[index].mAvailable == 0) {
		red   = 0x20;
		green = 0x20;
		blue  = 0x20;
	} else if (mMenuType == 3) {
		if (mItems[index].mType == mChr->GetAttachment()) {
			red   = 0x32;
			green = 0xC8;
			blue  = 0xC8;
		} else {
			red   = 0x32;
			green = 0x32;
			blue  = 0xC8;
		}
	} else if (index == mCursorIndex && mItems[index].mType == mChr->GetAttachment()) {
		red   = 0xC8;
		green = 0x64;
		blue  = 0x96;
	} else if (index == mCursorIndex) {
		red   = 0xC8;
		green = 0x64;
		blue  = 0x64;
	} else if (mItems[index].mType == mChr->GetAttachment()) {
		red   = 0x32;
		green = 0xC8;
		blue  = 0xC8;
	} else {
		red   = 0x32;
		green = 0x32;
		blue  = 0xC8;
	}
	if (index == mCursorIndex) {
		AddPulse(red, green, blue, this, index);
	}
	return ((u32)red << 24) | ((u8)green << 16) | ((u8)blue << 8);
}

// the costume ring's item set and menu defaults, run once when the player spawns.
// The GameCube split this over SetupPlayerRing/SetRingItems; the Wii gives each
// ring an Init that also latches the command line's menu type override
/**
 * @note Address: 0x800ED7E0
 * @note Size: 0x10C
 */
void DrsMenu::Init(XObjChr* chr)
{
	mChr         = chr;
	mOpen        = 0;
	mCursorIndex = 0;
	if (gCmdLineArgs.mAttachmentMenuType <= 3) {
		mMenuType = gCmdLineArgs.mAttachmentMenuType;
	} else {
		mMenuType = 0;
	}
	mFocus                   = 0;
	mKeepPointedItemOnOpen   = 0;
	mHeadTurn                = NAN;
	mRowOffset               = 0.0f;
	mFirstVisibleItem        = 0;
	mPendingFirstVisibleItem = -1;
	mLastPointedItem         = 3;
	_10                      = 1.0f;
	if (mMenuType == 3) {
		mItems[0].mType = 1;
		mItems[1].mType = 4;
		mItems[2].mType = 6;
		mItems[3].mType = 3;
		mItems[4].mType = 2;
		mItems[5].mType = 7;
		mItems[6].mType = 8;
		mItems[7].mType = 5;
	} else {
		mItems[0].mType = 3;
		mItems[1].mType = 5;
		mItems[2].mType = 4;
		mItems[3].mType = 1;
		mItems[4].mType = 6;
		mItems[5].mType = 8;
		mItems[6].mType = 7;
		mItems[7].mType = 2;
	}
	mFirstVisibleItem = 4;
	mRowOffset        = 0.9f;
}

/**
 * @note Address: 0x800ED8EC
 * @note Size: 0x2C8
 */
void DrsMenu::Open(s32 focus)
{
	if (mMenuType == 3) {
		s16 ids[] = { 0x18, 0x20, 0x22, 0x19, 0x1A, 0x1E, 0x1F, 0x21 };
		for (s32 i = 0; i < 8; i++) {
			if (mMenuType == 2) {
				mItems[i].mAvailable = 1;
			} else {
				mItems[i].mAvailable = FindOwnedInventoryItemIndex(mChr->mParams.mInventory.mItems, ids[i]) >= 0;
			}
		}
	} else {
		s16 ids[] = { 0x19, 0x21, 0x20, 0x18, 0x22, 0x1F, 0x1E, 0x1A };
		for (s32 i = 0; i < 8; i++) {
			if (mMenuType == 2) {
				mItems[i].mAvailable = 1;
			} else {
				mItems[i].mAvailable = FindOwnedInventoryItemIndex(mChr->mParams.mInventory.mItems, ids[i]) >= 0;
			}
		}
	}
	OctaMenu::Open(focus);
	if (mMenuType == 3) {
		if (mPendingFirstVisibleItem >= 0) {
			mLastPointedItem = mPendingFirstVisibleItem - 1;
			if (mLastPointedItem < 0) {
				mLastPointedItem += 7;
			}
			mPendingFirstVisibleItem = -1;
		} else if (mChr->mSuits.mCurrent != 0 && mKeepPointedItemOnOpen == 0) {
			for (s32 i = 0; i < 8; i++) {
				if (mItems[i].mType == mChr->mSuits.mCurrent) {
					mLastPointedItem = i - mFirstVisibleItem;
					if (mLastPointedItem < 0) {
						mLastPointedItem += 7;
					}
				}
			}
		}
	}
	mKeepPointedItemOnOpen = 0;
}

// the suits this menu's items actually equip; ids 0 and 5 aren't selectable
// suits (0 means "take the suit off"), anything else queues a suit change
/**
 * @note Address: 0x800EDBB4
 * @note Size: 0xFC
 */
void DrsMenu::ConfirmSelection()
{
	s8 canEquip[] = { 0, 1, 1, 1, 1, 0, 1, 1, 1 };
	s32 type      = mItems[mCursorIndex].mType;
	if (canEquip[type]) {
		XObjChr* player = mChr;
		if (type == player->mSuits.mCurrent) {
			if (player->mSuits.mChangeStep == 0) {
				player->mSuits.mRequested  = 0;
				player->mSuits.mChangeStep = 1;
			}
		} else if (player->mSuits.mChangeStep == 0) {
			player->mSuits.mRequested  = type;
			player->mSuits.mChangeStep = 1;
		}
	} else {
		XObjChr* player = mChr;
		if (player->mSuits.mChangeStep == 0) {
			player->mSuits.mRequested  = 0;
			player->mSuits.mChangeStep = 1;
		}
	}
}

// NONMATCHING: register allocation only -- retail puts the suit into
// r0 and the item type into r3, ours does the reverse
/**
 * @note Address: 0x800EDCB0
 * @note Size: 0x28
 */
BOOL DrsMenu::IsItemEquipped(s32 index)
{
	return mChr->mSuits.mCurrent == mItems[index].mType;
}

/**
 * @note Address: 0x800EDCD8
 * @note Size: 0xAC
 */
s32 DrsMenu::GetItemIconTextureIndex(s32 index)
{
	s32 icons[] = { 127, 98, 100, 99, 101, 127, 102, 103, 104 };
	if (index == -1) {
		return 0x6B;
	}
	if (index == -2) {
		return 0x6D;
	}
	if (mItems[index].mAvailable > 0) {
		return icons[mItems[index].mType];
	}
	return 0x69;
}

// NONMATCHING: compare operand order only (cmpw r3, r0 vs r0, r3)
/**
 * @note Address: 0x800EDD84
 * @note Size: 0x40
 */
const char* DrsMenu::GetItemLabel(s32 index)
{
	if (mItems[index].mAvailable > 0) {
		if (mChr->mSuits.mCurrent == mItems[index].mType) {
			return GetLocalizedInterfaceText(14);
		}
		return (const char*)GetCostumeName(mItems[index].mType);
	}
	return GetLocalizedInterfaceText(15);
}

// NONMATCHING: same remaining delta as AtcMenu::GetItemColor -- callee-save
// coloring, the prologue's stw/lwz interleave, one constant-block's value layout
/**
 * @note Address: 0x800EDDC4
 * @note Size: 0x1C8
 */
// NONMATCHING: as OctaMenu::GetItemColor, retail has a sine per channel
u32 DrsMenu::GetItemColor(s32 index)
{
	s32 red, green, blue;
	if (mItems[index].mAvailable == 0) {
		red   = 0x20;
		green = 0x20;
		blue  = 0x20;
	} else if (mMenuType == 3) {
		if (mItems[index].mType == mChr->mSuits.mCurrent) {
			red   = 0x32;
			green = 0xC8;
			blue  = 0xC8;
		} else {
			red   = 0x32;
			green = 0x32;
			blue  = 0xC8;
		}
	} else if (index == mCursorIndex && mItems[index].mType == mChr->mSuits.mCurrent) {
		red   = 0xC8;
		green = 0x64;
		blue  = 0x96;
	} else if (index == mCursorIndex) {
		red   = 0xC8;
		green = 0x64;
		blue  = 0x64;
	} else if (mItems[index].mType == mChr->mSuits.mCurrent) {
		red   = 0x32;
		green = 0xC8;
		blue  = 0xC8;
	} else {
		red   = 0x32;
		green = 0x32;
		blue  = 0xC8;
	}
	if (index == mCursorIndex) {
		AddPulse(red, green, blue, this, index);
	}
	return ((u32)red << 24) | ((u8)green << 16) | ((u8)blue << 8);
}

extern s32 gScreenSafeRight;

// the ring accepts menu input while fully faded in and past its opening glow
static inline u8 RingReady(const OctaMenu& ring)
{
	return ring.mOpen > 1 && (ring.mGlow == 0.0f || ring.mGlow == 1.0f);
}

static inline BOOL CanSelectEquipmentRing(const XObjChrMenu* menu)
{
	return RingReady(menu->mAtc) || RingReady(menu->mDrs);
}

static inline void FadeEquipmentRingIn(XObjChrMenu* menu, u32 frames)
{
	f32 fade    = menu->mFade + (1.0f / (0.18f * gRefreshRate)) * frames;
	menu->mFade = fade;
	if (fade >= 1.0f)
		menu->mFade = 1.0f;
}

static inline void FadeEquipmentRingOut(XObjChrMenu* menu, u32 frames)
{
	f32 fade    = menu->mFade - (1.0f / (0.25f * gRefreshRate)) * frames;
	menu->mFade = fade;
	if (fade <= 0.0f)
		menu->mFade = 0.0f;
}

// the pair of rings, pointer-driven on the Wii: the GameCube's UpdatePlayerEquipmentRings.
// mSel 0 is the attachment row on top, 1 the costume row; with the remote's
// pointer the rings follow mPointedItem, on pad buttons the remote's dpad or the
// X/L/R equivalents switch rows
// NONMATCHING: register allocation and scheduling: the float loads, the 0x4330 u32->f64 magic and
// the sound-call sites reschedule, and MWCC caches the second
// gGame.mEvt.mData.mScript check in a bool where retail reloads it. After each row switch
// retail also carries a few unreachable focus/cursor stores (0x800EE14C, 0x800EE1B4) that no
// branch reaches; a pointed item on the other row ends the block without a switch or sound. The
// rings it closes play their sound per branch in retail (see ClosePlayerEquipmentRings)
/**
 * @note Address: 0x800EDF8C
 * @note Size: 0x924
 */
extern "C" void UpdatePlayerEquipmentRings(XObjChrMenu* menu, u32 frames)
{
	BOOL active = gGame.mEvt.mData.mScript == NULL;
	if (CanSelectEquipmentRing(menu)) {
		if (gGame.mMenuControls & 1) {
			menu->mAtc.UpdatePointedItem(active);
			menu->mDrs.UpdatePointedItem(active);
		}
		if (active) {
			if (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid) {
				if (menu->mAtc.mMenuType == 3) {
					if ((gGame.mMenuControls & 2) && !(gWiiPointer.mButton & 0x0000100000000001)
					    && !(gWiiPointer.mButton & 0x0000200000000002)) {
						if (gWiiPointer.Check(4) && (menu->mSel == 1 || menu->mSel < 0)) {
							if (menu->mDrs.mPointedItem < 0) {
								menu->mSel              = 0;
								menu->mAtc.mFocus       = 0;
								menu->mDrs.mFocus       = 1;
								menu->mDrs.mCursorIndex = -1;
								PlayWiiSoundEffect(&gGame.mSound, 0xF3, 1.0f, 0.0f);
							}
						} else if (gWiiPointer.Check(8) && (menu->mSel == 0 || menu->mSel < 0)) {
							if (menu->mAtc.mPointedItem < 0) {
								menu->mSel              = 1;
								menu->mAtc.mFocus       = 1;
								menu->mAtc.mCursorIndex = -1;
								menu->mDrs.mFocus       = 0;
								PlayWiiSoundEffect(&gGame.mSound, 0xF3, 1.0f, 0.0f);
							}
						}
					}
				} else if (gWiiPointer.mTrigger & 0x6400000000000200) {
					menu->mSel = (menu->mSel + 1) % 2;
					FocusEquipmentRing(menu);
				}
			}
		}
	}
	if (RingReady(menu->mAtc) && RingReady(menu->mDrs)) {
		menu->mAtc.mHeadTurn = NAN;
		menu->mDrs.mHeadTurn = NAN;
	} else {
		menu->mAtc.mHeadTurn = 0.0f;
		menu->mDrs.mHeadTurn = 0.0f;
	}
	s32 result;
	if (menu->mSel == 0) {
		result = HandleEquipmentRingInput(&menu->mAtc, active);
		if (result == 0 && HandleEquipmentRingInput(&menu->mDrs, active) != 0) {
			menu->mSel = (menu->mSel + 1) % 2;
			FocusEquipmentRing(menu);
		}
		if (!active) {
			menu->mDrs.mLastPointedItem       = menu->mAtc.mLastPointedItem;
			menu->mDrs.mKeepPointedItemOnOpen = 0;
		}
	} else {
		result = HandleEquipmentRingInput(&menu->mDrs, active);
		if (result == 0 && HandleEquipmentRingInput(&menu->mAtc, active) != 0) {
			menu->mSel = (menu->mSel + 1) % 2;
			FocusEquipmentRing(menu);
		}
		if (!active) {
			menu->mAtc.mLastPointedItem       = menu->mDrs.mLastPointedItem;
			menu->mAtc.mKeepPointedItemOnOpen = 0;
		}
	}
	if (menu->mAtc.mOpen > 0) {
		// he turns to face the camera, except in first person
		if (gGame.GetStatusFlags(0x100) == 0) {
			gGame.GetPlayer()->SetRotateY(PI + gGame.mMotionControlCamera.mCamera.mView.mAngle.y, DEG2RAD * 8.0f);
		}
		if (gGame.mEvt.mData.mScript == NULL && gWiiPointer.Check(2)) {
			result = -1;
		}
	}
	if (result != 0) {
		ClosePlayerEquipmentRings(menu, result);
	}
	UpdateEquipmentRingAnimation(&menu->mAtc, frames);
	UpdateEquipmentRingAnimation(&menu->mDrs, frames);
	if (menu->IsOpen()) {
		if (menu->IsOpening()) {
			if (menu->mFade < 1.0f) {
				if (menu->mAtc.mMenuType == 3) {
					if (menu->mSel >= 0) {
						FadeEquipmentRingIn(menu, frames);
					} else {
						FadeEquipmentRingOut(menu, frames);
					}
				} else {
					FadeEquipmentRingIn(menu, frames);
				}
			}
		} else if (menu->IsClosing() && menu->mFade > 0.0f) {
			FadeEquipmentRingOut(menu, frames);
		}
	} else if (gGame.GetStatusFlags(0x400)) {
		// both rings are shut, clear the menu flag OpenMenus set
		gGame.ClearStatusFlags(0x400);
		gGame.GetPlayer()->mPad.Update(gWiiGameCubePads, 0);
	}
}

/**
 * @note Address: 0x800EE8B0
 * @note Size: 0x9FC
 */
// NONMATCHING: retail keeps the pointed/override flags in separate registers where MWCC
// short-circuits through branches, it saves f21/f22 for the hint loop's x/y and
// alpha, and the float loads, the 0x4330 u32->f64 magic and the icon/tex arg setup reschedule;
// retail reads the hint outline offsets from a writable .data copy of the ring's table
extern "C" void DrawPlayerEquipmentRings(XObjChrMenu* menu)
{
	if (menu->mSel == 0) {
		DrawEquipmentRing(&menu->mDrs);
		DrawEquipmentRing(&menu->mAtc);
	} else {
		DrawEquipmentRing(&menu->mAtc);
		DrawEquipmentRing(&menu->mDrs);
	}
	if (menu->mAtc.mMenuType == 3) {
		if (menu->mSel == 0) {
			menu->mTargetY = menu->mAtc.mCursorY;
			menu->mTargetX = menu->mAtc.mCursorX;
		} else if (menu->mSel == 1) {
			menu->mTargetY = menu->mDrs.mCursorY;
			menu->mTargetX = menu->mDrs.mCursorX;
		} else {
			menu->mTargetY = 0.0f;
			menu->mTargetX = 0.0f;
		}
		if (menu->mFade < 1.0f) {
			menu->mCursorY = menu->mTargetY;
			menu->mCursorX = menu->mTargetX;
		} else {
			menu->mCursorY += 0.7f * (menu->mTargetY - menu->mCursorY);
			menu->mCursorX += 0.7f * (menu->mTargetX - menu->mCursorX);
		}
		f32 radius = 40.0f * menu->mFade;
		f32 y      = menu->mCursorY;
		f32 x      = menu->mCursorX;

		// the cursor is drawn solid while a ring is pointed at or the remote's
		// dpad took over, half-transparent while nothing is under the pointer
		BOOL show = TRUE;
		if (gGame.mEvt.mData.mScript == NULL) {
			if (menu->mSel == 0) {
				if (menu->mAtc.mPointedItem < 0
				    && !((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid))) {
					show = FALSE;
				}
			} else {
				show = FALSE;
			}
			if (!show) {
				show = menu->mSel == 1
				    && !(menu->mDrs.mPointedItem < 0
				         && !((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)));
			}
		}
		f32 alpha = show ? menu->mFade : 0.5f * menu->mFade;

		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_NEQUAL, GX_FALSE);
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LESS, GX_FALSE);
		gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
		(&gGame.mTpl)->mTex.Init(&gGame.mTpl.mPalette->descriptorArray[110 - StatusTextureOffset], 0);
		CTexObj tex = gGame.mTpl.mTex;
		DrawGsTexturedQuad(&gGame.mGs, &tex, 0xFFFFFF00 | (u32)(255.0f * alpha), 0xFFFFFF00 | (u32)(255.0f * alpha),
		                   0xFFFFFF00 | (u32)(255.0f * alpha), 0xFFFFFF00 | (u32)(255.0f * alpha), x, y, 0.0f, 2.0f * radius, 2.0f * radius,
		                   0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
		if (gGame.mMenuControls & 2) {
			if ((RingReady(menu->mAtc) || RingReady(menu->mDrs)) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)) {
				fn_8002BBD8(&gGame.mGs, x + 0.6f * radius, y + 0.4f * radius);
			} else {
				fn_8002BBDC(&gGame.mGs);
			}
		}
		return;
	}

	struct Hint {
		s32 icon;
		const char* label;
	};
	Hint hints[]    = { { 8, NULL }, { 5, NULL }, { 5, NULL } };
	hints[0].label  = GetLocalizedInterfaceText(10);
	hints[1].label  = GetLocalizedInterfaceText(11);
	hints[2].label  = GetLocalizedInterfaceText(12);
	s32 order[2][2] = { { 0, 1 }, { 0, 2 } };

	f32 textSize = 20.0f;
	f32 iconSize = 1.2f * textSize;
	f32 edge     = gScreenSafeRight - 0x10 + 100.0f * (1.0f - std::sinf(HALF_PI * menu->mFade));
	f32 top      = gScreenSafeTop + 0x10;
	for (s32 row = 0; row < 2; ++row) {
		s32 which = order[menu->mSel][row];
		f32 x     = edge - MeasureGameTextWidth(&gGame.mGs, hints[row].label, TRUE, textSize);
		f32 y     = top + iconSize * row;
		for (s32 j = 0; j < 4; ++j) {
			u32 alpha = (u32)(255.0f * menu->mFade);
			DrawGsProportionalTextFormat(&gGame.mGs, alpha, hints[which].label, x + kEquipmentOutlineX[j], y + kEquipmentOutlineY[j], 0.0f,
			                             textSize, textSize);
		}
		u32 color = 0xFFFFFF00 | (u32)(255.0f * menu->mFade);
		DrawGsProportionalTextFormat(&gGame.mGs, color, hints[which].label, x, y, 0.0f, textSize, textSize);
		(&gGame.mTpl)->mTex.Init(&gGame.mTpl.mPalette->descriptorArray[119 - StatusTextureOffset], 0);
		CTexObj tex = gGame.mTpl.mTex;
		PSMTXScale(tex.mTexMtx.mMtx[2], 1.0f / 17.0f, 1.0f, 1.0f);
		tex.mTexMtx.mDirty = TRUE;
		PSMTXTrans(tex.mTexMtx.mMtx[0], (1.0f / 17.0f) * hints[which].icon, 0.0f, 0.0f);
		tex.mTexMtx.mDirty = TRUE;
		gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
		color = 0xFFFFFF00 | (u32)(255.0f * menu->mFade);
		DrawGsTexturedQuad(&gGame.mGs, &tex, color, color, color, color, x - 0.5f * iconSize, y + 0.5f * textSize, 0.0f, iconSize, iconSize,
		                   0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
	}
}

/**
 * @note Address: 0x800EF2AC
 * @note Size: 0xF8
 */
// NONMATCHING: retail plays the sound in each branch of a 0 / above 0 / below 0 chain (0x800EF2E8,
// 0x800EF320, 0x800EF344), as GameCube retail does
extern "C" void ClosePlayerEquipmentRings(XObjChrMenu* menu, s32 result)
{
	PlayWiiSoundEffect(&gGame.mSound, result > 0 ? 0xF5 : 0xF3, 1.0f, 0.0f);
	if (result <= 0 && menu->mAtc.mMenuType != 3)
		menu->mSel = menu->mPrevSel;
	menu->mAtc.Select(result);
	menu->mDrs.Select(result);
}

/**
 * @note Address: 0x800EF3A4
 * @note Size: 0x14
 */
void OctaMenu::OpenActive()
{
	Open(0);
}

// the visible slot each pointed-at item starts on: the last slot sits under the
// pointer when the ring opens, so an item's slot is (item + 6) % 7 written as a table
static const s32 sAtcPointedItemSlot[7] = { 6, 0, 1, 2, 3, 4, 5 };
static const s32 sDrsPointedItemSlot[7] = { 6, 0, 1, 2, 3, 4, 5 };

// NONMATCHING: register allocation, and the table: retail's lbl_80305B58 is in .data, ours in
// .rodata
/**
 * @note Address: 0x800EF3B8
 * @note Size: 0x20
 */
void XObjChrMenu::PointAtcItem(s32 item)
{
	mAtc.mKeepPointedItemOnOpen = 1;
	mAtc.mLastPointedItem       = sAtcPointedItemSlot[item];
}

// NONMATCHING: register allocation, and the table: retail reads lbl_80305B74, a .data block
// shared with the ring drivers, ours its own table in .rodata
/**
 * @note Address: 0x800EF3D8
 * @note Size: 0x20
 */
void XObjChrMenu::PointDrsItem(s32 item)
{
	mDrs.mKeepPointedItemOnOpen = 1;
	mDrs.mLastPointedItem       = sDrsPointedItemSlot[item];
}

// the yes/no menu's confirm and cancel, split out of the GameCube's
// HandleOXMenuInput; the head-aim record reset runs either way
// NONMATCHING: instruction stream matches with menu->mChr read at each
// site (a chr local pins it in a callee-save and grows the frame); remaining
// delta is the r4/r5 swap on the aim pointer and two stores in the other order
/**
 * @note Address: 0x800EF3F8
 * @note Size: 0x194
 */
extern "C" void ConfirmOXMenuSelection(OXMenu* menu, s32 result)
{
	menu->mStarted = -1;
	if (result != 0) {
		if (result > 0) {
			PlayWiiSoundEffect(&gGame.mSound, 0xF5, 1.0f, 0.0f);
			menu->mConfirmedIndex = menu->mSelectedIndex;
			menu->mChr->SetAnim(0x78, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
			if (!(menu->mCrossMask & (1 << menu->mConfirmedIndex))) {
				ShowOXCircle(&((XObjChr*)menu->mChr)->mOXObj);
			} else {
				ShowOXCross(&((XObjChr*)menu->mChr)->mOXObj);
			}
		} else if (result < 0) {
			PlayWiiSoundEffect(&gGame.mSound, 0xF3, 1.0f, 0.0f);
			menu->mConfirmedIndex = -1;
			menu->mChr->SetAnim(0x5F, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			menu->mChr->SetRotateY(menu->mStartRot, DEG2RAD * 12.0f);
		}
	}
	XObjScnCamInitRec* aim = &((XObjChr*)menu->mChr)->mHeadAimRecord;
	aim->mSnap[0] = aim->mSnap[1] = 2;
	aim->mTargetObject            = NULL;
	aim->mTarget.x                = NAN;
	aim->mCamera                  = NULL;
	aim->mPitch                   = NAN;
	aim->mYaw                     = NAN;
	aim->m_2C                     = 0.0f;
	aim->m_30                     = 0.0f;
	aim->mRotation.mTarget.x      = 0.0f;
	aim->mRotation.mTarget.y      = 0.0f;
	aim->mRotation.mTarget.z      = 0.0f;
}

// the yes/no menu's input on the Wii: like the GameCube's HandleOXMenuInput the
// selection moves left and right and the confirm action picks it, but the remote's
// pointer can also hover a mark. the marks orbit a base point that is the chr's
// projected neck joint, or a fixed bottom-center spot while the 0x100 status is up;
// the stick moves the selection only where gGame.mMenuControls gives it to the pad
// NONMATCHING: the projection locals now occupy retail's stack slots; retail copies arg as
// words (lwz/stw), ours as floats (lfs/stfs); marker math and the float-register/constant-pool
// schedule still differ.
/**
 * @note Address: 0x800EF58C
 * @note Size: 0x804
 */
extern "C" void HandleOXMenuInput(OXMenu* menu, CPad* pad)
{
	if (menu->mStarted > 0) {
		if (!gGame.GetStatusFlags(0x100)) {
			menu->mChr->SetRotateY(PI + gGame.mMotionControlCamera.mCamera.mView.mAngle.y, DEG2RAD * 8.0f);
		}
		s32 lastPointed = menu->_10;
		menu->_10       = -1;
		if (gWiiPointer.mPointerValid) {
			Vec pointer = gWiiPointer.mPointer;
			f32 fade    = menu->mFade;
			f32 spacing = 90.0f;
			f32 size    = 70.0f;
			f32 scale   = 1.0f;
			f32 sx, sy;
			if (gGame.GetStatusFlags(0x100)) {
				sx = gPointerScreenWidth / 2;
				sy = gScreenSafeBottom;
			} else {
				Vec arg;
				Vec pos    = { 0.0f, 0.0f, 0.0f };
				CVec joint = menu->mChr->GetJointWorldPos("neck");
				pos.y      = joint.y - menu->mChr->GetPos()->y;
				arg        = pos;
				menu->mChr->ProjectOffsetToScreen(&arg, &sx, &sy, NULL, NULL);
			}
			for (s32 i = 0; i < 2; i++) {
				f32 mx = sx + scale * (spacing * i - spacing * 0.5f);
				f32 my = sy - size * (f32)sin(130.0f * DEG2RAD) - (0.3f * size) * scale;
				if (mx < gScreenSafeLeft || mx > gScreenSafeRight || my < gScreenSafeTop || my > gScreenSafeBottom) {
					sx = gPointerScreenWidth / 2;
					sy = gScreenSafeBottom;
					break;
				}
			}
			f32 baseY;
			if (gGame.GetStatusFlags(0x100)) {
				baseY = sy - 0.8f * size;
			} else {
				baseY = sy - size * (f32)sin(130.0f * DEG2RAD * fade) - (0.3f * size) * scale;
			}
			for (s32 i = 0; i < 2; i++) {
				f32 bob  = 4.0f * (f32)sin(menu->mMark[i].mSpin);
				f32 half = (4.0f + size) * menu->mMark[i].mScale * (f32)sin(120.0f * DEG2RAD * fade);
				f32 mx;
				if (gGame.GetStatusFlags(0x100)) {
					mx = sx + (spacing * i - spacing * 0.5f);
				} else {
					mx = sx + scale * (fade * (spacing * i - spacing * 0.5f));
				}
				f32 my = baseY + bob;
				if (pointer.x >= mx - half && pointer.x <= mx + half && pointer.y >= my - half && pointer.y <= my + half) {
					menu->_10 = i;
					break;
				}
			}
		} else if ((gGame.mMenuControls & 2) && (gGame.mMenuControls & 1) && gWiiPointer.mPointerChanged) {
			PlayWiiSoundEffect(&gGame.mSound, 0xF4, 1.0f, 0.0f);
		}
		if (menu->_10 >= 0) {
			if (menu->mSelectedIndex != menu->_10 || lastPointed < 0) {
				menu->mSelectedIndex = menu->_10;
				PlayWiiSoundEffect(&gGame.mSound, 0xF4, 1.0f, 0.0f);
			}
		} else if ((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)) {
			if (gWiiPointer.Check(0x20)) {
				if (menu->mSelectedIndex + 1 < 2) {
					menu->mSelectedIndex = menu->mSelectedIndex + 1;
					PlayWiiSoundEffect(&gGame.mSound, 0xF4, 1.0f, 0.0f);
				}
			} else if (gWiiPointer.Check(0x10)) {
				if (menu->mSelectedIndex - 1 >= 0) {
					menu->mSelectedIndex = menu->mSelectedIndex - 1;
					PlayWiiSoundEffect(&gGame.mSound, 0xF4, 1.0f, 0.0f);
				}
			}
		}
		XObjChr* chr           = (XObjChr*)menu->mChr;
		XObjScnCamInitRec* aim = &chr->mHeadAimRecord;
		if (menu->_10 < 0 && (!(gGame.mMenuControls & 2) || ((gGame.mMenuControls & 1) && gWiiPointer.mPointerValid))) {
			aim->mSnap[0] = aim->mSnap[1] = 2;
			aim->mTargetObject            = NULL;
			aim->mTarget.x                = NAN;
			aim->mCamera                  = NULL;
			aim->mPitch                   = NAN;
			aim->mYaw                     = NAN;
			aim->m_2C                     = 0.0f;
			aim->m_30                     = 0.0f;
			aim->mRotation.mTarget.x      = 0.0f;
			aim->mRotation.mTarget.y      = 0.0f;
			aim->mRotation.mTarget.z      = 0.0f;
		} else {
			f32 angle     = menu->mSelectedIndex == 0 ? DEG2RAD * -20.0f : DEG2RAD * 20.0f;
			aim->mSnap[0] = aim->mSnap[1] = 1;
			aim->mTargetObject            = NULL;
			aim->mTarget.x                = NAN;
			aim->mCamera                  = NULL;
			aim->mPitch                   = NAN;
			aim->mYaw                     = angle;
		}
		if (!gGame.GetStatusFlags(0x20) && 1.0f == menu->mFade) {
			if (menu->_10 >= 0 || ((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid))) {
				if (gWiiPointer.Check(1)) {
					ConfirmOXMenuSelection(menu, 1);
				}
			}
		}
	}
}

// the yes/no menu's per-frame update, the GameCube's UpdateOXMenuTransition with
// two Wii deltas: the selected mark only grows while the menu is "armed" -- the
// pointer hovers a mark (mSelectedIndex mirrors _10 then), or the stick drives it
// under the same menu-controls gate HandleOXMenuInput uses -- and the anim id is a
// virtual GetAnimId per test where the GameCube read mAnimId once
/**
 * @note Address: 0x800EFD90
 * @note Size: 0x370
 */
extern "C" void UpdateOXMenuTransition(OXMenu* menu, u32 frames)
{
	if (menu->mStarted > 0) {
		if (menu->mFade < 1.0f) {
			f32 fade    = menu->mFade + (1.0f / (0.3f * gRefreshRate)) * frames;
			menu->mFade = fade;
			if (fade >= 1.0f) {
				menu->mFade = 1.0f;
			}
		}
	} else if (menu->mStarted < 0) {
		if (menu->mFade > 0.0f) {
			f32 fade    = menu->mFade - (1.0f / (0.3f * gRefreshRate)) * frames;
			menu->mFade = fade;
			if (fade <= 0.0f) {
				menu->mFade = 0.0f;
			}
		}
		if (0.0f == menu->mFade) {
			if (menu->mChr->GetAnimId() != 0x78 && menu->mChr->GetAnimId() != 0xEF && menu->mChr->GetAnimId() != 0x13B) {
				menu->mStarted = 0;
				gGame.ClearStatusFlags(0x800);
				menu->mChr->SetRotateY(menu->mStartRot, DEG2RAD * 12.0f);
				gGame.GetPlayer()->mPad.Update(gWiiGameCubePads, 0);
			}
		}
	}
	if (menu->mFade > 0.0f) {
		for (s32 i = 0; i < 2; ++i) {
			menu->mMark[i].mSpin += DEG2RAD * 8.0f * frames;
			menu->mMark[i].mTilt += DEG2RAD * 3.0f * frames;
			if (i == menu->mSelectedIndex
			    && (menu->_10 >= 0 || ((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)))) {
				menu->mMark[i].mScale += 0.05f * frames;
				if (menu->mMark[i].mScale > 0.8f) {
					menu->mMark[i].mScale = 0.8f;
				}
			} else {
				menu->mMark[i].mScale -= 0.05f * frames;
				if (menu->mMark[i].mScale < 0.5f) {
					menu->mMark[i].mScale = 0.5f;
				}
			}
			((XObj*)&menu->mMark[i].mObj)->UpdateObject(frames);
		}
	}
}

// NONMATCHING: residual is register numbering and instruction scheduling only. Retail assigns the
// angle constant to f26, 0.0f to f27 and the radii to f28/f29; this build assigns 10.0f to f26,
// the angle constant to f27, 0.0f to f28 and the radii to f29/f30, and interleaves the loads
// differently. The rematerialized `(TWO_PI / 24.0f) * i` per trig call and the recomputed
// `&vertices[i * 2]` (byte-offset induction variable, s32 j = i * 2) now match retail's shape.
/**
 * @note Address: 0x800F0100
 * @note Size: 0x45C
 */
extern "C" void DrawMenuRing(Mtx transform, f32 firstRadius, f32 secondRadius, u32 color, BOOL separate)
{
	Vec vertices[50];
	for (s32 i = 0; i < 25; i++) {
		s32 j             = i * 2;
		vertices[j + 1].x = -(secondRadius * std::sinf((TWO_PI / 24.0f) * i));
		vertices[j + 1].y = secondRadius * std::cosf((TWO_PI / 24.0f) * i);
		vertices[j + 1].z = 10.0f;
		vertices[j].x     = -(firstRadius * std::sinf((TWO_PI / 24.0f) * i));
		vertices[j].y     = firstRadius * std::cosf((TWO_PI / 24.0f) * i);
		vertices[j].z     = 10.0f;
	}
	PSMTXMultVecArray(transform, vertices, vertices, 50);
	DrawGsTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, vertices, color, 50);

	for (s32 i = 0; i < 25; i++) {
		s32 j             = i * 2;
		vertices[j + 1].x = -(firstRadius * std::sinf((TWO_PI / 24.0f) * i));
		vertices[j + 1].y = firstRadius * std::cosf((TWO_PI / 24.0f) * i);
		vertices[j + 1].z = 10.0f;
		vertices[j].x     = -(firstRadius * std::sinf((TWO_PI / 24.0f) * i));
		vertices[j].y     = firstRadius * std::cosf((TWO_PI / 24.0f) * i);
		vertices[j].z     = 0.0f;
	}
	PSMTXMultVecArray(transform, vertices, vertices, 50);
	if (separate) {
		for (s32 i = 0; i < 48; i += 2)
			DrawGsTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, &vertices[i], color, 4);
	} else {
		DrawGsTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, vertices, color, 50);
	}

	for (s32 i = 0; i < 25; i++) {
		s32 j             = i * 2;
		vertices[j + 1].x = -(secondRadius * std::sinf((TWO_PI / 24.0f) * i));
		vertices[j + 1].y = secondRadius * std::cosf((TWO_PI / 24.0f) * i);
		vertices[j + 1].z = 0.0f;
		vertices[j].x     = -(secondRadius * std::sinf((TWO_PI / 24.0f) * i));
		vertices[j].y     = secondRadius * std::cosf((TWO_PI / 24.0f) * i);
		vertices[j].z     = 10.0f;
	}
	PSMTXMultVecArray(transform, vertices, vertices, 50);
	if (separate) {
		for (s32 i = 0; i < 48; i += 2)
			DrawGsTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, &vertices[i], color, 4);
	} else {
		DrawGsTrianglePrimitive(&gGame.mGs, GX_TRIANGLESTRIP, gGame.mGs.mCamera->mViewMtx, vertices, color, 50);
	}
}

// NONMATCHING: reconstructed from the GameCube JP geometry path plus the Wii safe-area/pointer
// additions (gScreenSafe* bounds recenter, mMenuControls pointer-hint gate). Residual: FPR/GPR
// scheduling and temporary layout differ from retail throughout the two-draw loop.
/**
 * @note Address: 0x800F055C
 * @note Size: 0xBB4
 */
extern "C" void DrawOXMenu(OXMenu* menu)
{
	if (!(menu->mFade > 0.0f))
		return;

	f32 fade = menu->mFade;
	f32 screenX, screenY;
	if (gGame.GetStatusFlags(0x100)) {
		screenX = gPointerScreenWidth / 2;
		screenY = gScreenSafeBottom;
	} else {
		XObj* chr  = menu->mChr;
		Vec offset = { 0.0f, 0.0f, 0.0f };
		offset.y   = chr->GetJointWorldPos("neck").y - chr->GetPos()->y;
		Vec anchor = offset;
		menu->mChr->ProjectOffsetToScreen(&anchor, &screenX, &screenY, NULL, NULL);
	}
	// both marks must stay inside the safe screen area, otherwise the menu recenters
	f32 spacing = 90.0f;
	f32 drop    = 70.0f;
	f32 spread  = 1.0f;
	for (s32 i = 0; i < 2; i++) {
		f32 testX = screenX + spread * (spacing * i - spacing * 0.5f);
		f32 testY = screenY - drop * std::sinf(2.268928f) - (0.3f * drop) * spread;
		if (testX < gScreenSafeLeft || testX > gScreenSafeRight || testY < gScreenSafeTop || testY > gScreenSafeBottom) {
			screenX = gPointerScreenWidth / 2;
			screenY = gScreenSafeBottom;
			break;
		}
	}
	f32 yBase = gGame.GetStatusFlags(0x100) ? screenY - 0.8f * drop : screenY - drop * std::sinf(2.268928f * fade) - (0.3f * drop) * spread;
	SetGsChannelEnabled(&gGame.mGs, 0, 1);
	for (s32 i = 0; i < 2; ++i) {
		OXMenuMark& mark = menu->mMark[i];
		f32 bob          = 4.0f * std::sinf(mark.mSpin);
		f32 pitch        = 10.0f * std::sinf(mark.mTilt);
		f32 yaw          = 10.0f * std::sinf(0.5f * mark.mTilt);
		f32 roll         = 10.0f * std::sinf(0.7f * mark.mTilt);
		f32 size         = mark.mScale * std::sinf(2.0943952f * fade);

		f32 x = gGame.GetStatusFlags(0x100) ? screenX + (spacing * i - spacing * 0.5f)
		                                    : screenX + spread * (fade * (spacing * i - spacing * 0.5f));
		if ((gGame.mMenuControls & 2) && i == menu->mSelectedIndex) {
			if (menu->mStarted > 0 && menu->mFade == 1.0f && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)) {
				fn_8002BBD8(&gGame.mGs, x, yBase + 0.2f * drop);
			} else {
				fn_8002BBDC(&gGame.mGs);
			}
		}
		Mtx translation, rotX, rotY, rotZ, transform;
		PSMTXTrans(translation, x, yBase + bob, 50.0f);
		PSMTXRotRad(rotX, 'x', DEG2RAD * pitch);
		PSMTXRotRad(rotY, 'y', DEG2RAD * yaw);
		PSMTXRotRad(rotZ, 'z', DEG2RAD * roll);
		PSMTXConcat(translation, rotZ, transform);
		PSMTXConcat(transform, rotX, transform);
		PSMTXConcat(transform, rotY, transform);
		SetGsChannelEnabled(&gGame.mGs, 0, 0);
		gGame.mGs.mCurRenderState->SetCullMode(GX_CULL_BACK);
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LESS, GX_FALSE);
		f32 border     = 0.02f;
		f32 crossScale = size + border;
		u32 edgeColor;
		if (i == menu->mSelectedIndex
		    && (menu->_10 >= 0 || ((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)))) {
			edgeColor = 0xffffff00 | (u32)(150.0f * fade);
		} else {
			edgeColor = 0x64646400 | (u32)(150.0f * fade);
		}
		s32 mask = 1 << i;
		if (!(menu->mCrossMask & mask)) {
			gGame.mGs.mCurRenderState->SetCullMode(GX_CULL_FRONT);
			DrawMenuRing(transform, 1.05f * ((drop + 4.0f) * size), 0.55f * ((drop + 4.0f) * size), edgeColor, FALSE);
		} else {
			DrawGsCube(&gGame.mGs, edgeColor, x, yBase + bob, 50.0f, DEG2RAD * pitch, DEG2RAD * yaw, DEG2RAD * (45.0f + roll),
			           (0.3f + 3.0f * border) * ((drop + 4.0f) * crossScale), 2.0f * ((drop + 4.0f) * crossScale),
			           0.3f * ((drop + 4.0f) * size));
			DrawGsCube(&gGame.mGs, edgeColor, x, yBase + bob, 50.0f, DEG2RAD * pitch, DEG2RAD * yaw, DEG2RAD * (45.0f + roll),
			           2.0f * ((drop + 4.0f) * crossScale), (0.3f + 3.0f * border) * ((drop + 4.0f) * crossScale),
			           0.3f * ((drop + 4.0f) * size));
		}
		SetGsChannelEnabled(&gGame.mGs, 0, 1);
		gGame.mGs.mCurRenderState->SetCullMode(GX_CULL_FRONT);
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LESS, GX_TRUE);
		s32 r, g, b;
		if (!(menu->mCrossMask & mask)) {
			r = 255;
			g = 0;
			b = 0;
		} else {
			r = 0;
			g = 99;
			b = 209;
		}
		if (i == menu->mSelectedIndex
		    && (menu->_10 >= 0 || ((gGame.mMenuControls & 2) && (!(gGame.mMenuControls & 1) || !gWiiPointer.mPointerValid)))) {
			r *= 0.8f + 0.1f * std::sinf(1.2f * mark.mSpin);
			g *= 0.8f + 0.1f * std::sinf(1.2f * mark.mSpin);
			b *= 0.8f + 0.1f * std::sinf(1.2f * mark.mSpin);
		} else {
			r = (s32)(r * 0.5f);
			g = (s32)(g * 0.5f);
			b = (s32)(b * 0.5f);
		}
		u32 color = ((u32)r << 24) | ((u32)g << 16) | ((u32)b << 8) | (u32)(255.0f * fade);
		if (!(menu->mCrossMask & mask)) {
			DrawMenuRing(transform, (drop + 4.0f) * size, 0.6f * ((drop + 4.0f) * size), color, TRUE);
		} else {
			DrawGsCube(&gGame.mGs, color, x, yBase + bob, 50.0f, DEG2RAD * pitch, DEG2RAD * yaw, DEG2RAD * (45.0f + roll),
			           0.3f * ((drop + 4.0f) * size), 2.0f * ((drop + 4.0f) * size), 0.3f * ((drop + 4.0f) * size));
			DrawGsCube(&gGame.mGs, color, x, yBase + bob, 50.0f, DEG2RAD * pitch, DEG2RAD * yaw, DEG2RAD * (45.0f + roll),
			           2.0f * ((drop + 4.0f) * size), 0.3f * ((drop + 4.0f) * size), 0.3f * ((drop + 4.0f) * size));
		}
	}
	SetGsChannelEnabled(&gGame.mGs, 0, 0);
	gGame.mGs.mCurRenderState->SetCullMode(GX_CULL_BACK);
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
}

/**
 * @note Address: 0x800F1110
 * @note Size: 0x250
 */
extern "C" void StartPointParticles(PointPtcl* ptcl, s32 type, s32 amount)
{
	ptcl->mType           = type;
	ptcl->display.mState  = 1;
	ptcl->display.mAmount = amount;
	switch (type) {
	case 0: // a negative amount draws in red
		ptcl->display.colors.mColor  = amount >= 0 ? 0xCECEFF00 : 0xFF000000;
		ptcl->display.colors.mColor2 = amount >= 0 ? 0xE037EE00 : 0xFF000000;
		ptcl->burst.mNum             = nw4r::math::FAbs(amount);
		if (ptcl->burst.mNum > 40)
			ptcl->burst.mNum = 40;
		for (s32 i = 0; i < ptcl->burst.mNum; ++i)
			ptcl->burst.mPtcls[i].mState = -1; // -1 draws texture 154
		break;
	case 2:
		ptcl->display.colors.mColor  = amount >= 0 ? 0xEFEBC500 : 0xFF000000;
		ptcl->display.colors.mColor2 = amount >= 0 ? 0xEDA83600 : 0xFF000000;
		ptcl->burst.mNum             = nw4r::math::FAbs(amount);
		if (ptcl->burst.mNum > 40)
			ptcl->burst.mNum = 40;
		for (s32 i = 0; i < ptcl->burst.mNum; ++i)
			ptcl->burst.mPtcls[i].mState = -2; // -2 draws texture 152
		break;
	case 3:
		ptcl->display.colors.mColor  = amount >= 0 ? 0xCECEFF00 : 0xFF000000;
		ptcl->display.colors.mColor2 = amount >= 0 ? 0x5959FF00 : 0xFF000000;
		ptcl->burst.mNum             = nw4r::math::FAbs(amount);
		if (ptcl->burst.mNum > 40)
			ptcl->burst.mNum = 40;
		for (s32 i = 0; i < ptcl->burst.mNum; ++i)
			ptcl->burst.mPtcls[i].mState = -3; // -3 draws texture 153
		break;
	default:
		ptcl->display.colors.mColor  = 0xFFFFFF00;
		ptcl->display.colors.mColor2 = 0xFFFFFF00;
		ptcl->burst.mNum             = 40;
		for (s32 i = 0; i < ptcl->burst.mNum; ++i)
			ptcl->burst.mPtcls[i].mState = 5; // a positive state is a polygon's sides
		break;
	}
}

// NONMATCHING: retail unrolls the two stagger-fade loops 8x and schedules the -i neg/xoris/lfd
// sequence differently inside the unroll; the state machine, digit decomposition and burst
// initialization match the GameCube source shape.
/**
 * @note Address: 0x800F1360
 * @note Size: 0xAF8
 */
extern "C" void UpdatePointParticleDisplay(PointPtcl* ptcl, u32 frames)
{
	PointDisplay& display = ptcl->display;
	PointBurst& burst     = ptcl->burst;
	if (display.mState == 1) { // build the digit strip
		s32 value      = nw4r::math::FAbs(display.mAmount);
		display.mCount = 0;
		while (display.mCount < 10) {
			display.digits[display.mCount].glyph = value % 10;
			value /= 10;
			++display.mCount;
			if (!value)
				break;
		}
		if (ptcl->mType == 1) {
			display.digits[display.mCount].glyph = 76; // glyph 76 is the icon
			++display.mCount;
		}
		for (s32 i = display.mCount - 1; i >= 0; --i)
			display.digits[display.mCount - 1 - i].fade = 0.15f * -i; // the digits come in staggered
		display.mState = 2;
		burst.mState   = 1;
		for (s32 i = 0; i < burst.mNum; ++i) {
			PointPtclOne& particle = burst.mPtcls[i];
			particle.mColor        = (100 + rand() % 156) << 24 | (100 + rand() % 156) << 16 | (100 + rand() % 156) << 8;
			particle.mFade         = 1.0f + 0.02f * i;
			// Retail consumes a random angle before assigning the evenly spaced directions, and stores the fade a second time.
			particle.mAngle = DEG2RAD * (rand() % 360);
			particle.mFade  = 1.0f + 0.02f * i;
			if (display.mAmount >= 0) {
				particle.mAngularSpeed = DEG2RAD * ((3000 - rand() % 6000) / 500.f);
				particle.mSpeed        = -(10000 + rand() % 10000) / 200.f;
			} else {
				particle.mAngularSpeed = DEG2RAD * ((3000 - rand() % 6000) / 1000.f);
				particle.mSpeed        = (10000 + rand() % 10000) / 200.f;
			}
			particle.mAngle     = DEG2RAD * ((360 / burst.mNum) * i);
			particle.mLastAngle = 0;
		}
	} else if (display.mState == 2) { // fading in
		s32 moving = 0;
		for (s32 i = display.mCount - 1; i >= 0; --i) {
			f32& fade = display.digits[i].fade;
			if (fade < 1.f) {
				if ((fade += 0.08f * frames) > 1.f)
					fade = 1.f;
				++moving;
			}
		}
		if (!moving) {
			display.mState = 3;
			for (s32 i = display.mCount - 1; i >= 0; --i)
				display.digits[display.mCount - 1 - i].fade = 1.f + 0.15f * i;
			display.holdFrames = 0.2f * gRefreshRate;
		}
	} else if (display.mState == 3) { // hold, then fade out
		if (display.holdFrames > 0.f) {
			if ((display.holdFrames -= frames) <= 0.f)
				display.holdFrames = 0.f;
		} else {
			s32 moving = 0;
			for (s32 i = display.mCount - 1; i >= 0; --i) {
				f32& fade = display.digits[i].fade;
				if (fade > 0.f) {
					if ((fade -= 0.08f * frames) < 0.f)
						fade = 0.f;
					++moving;
				}
			}
			if (!moving)
				display.mState = 0;
		}
	}
	if (burst.mState == 1) {
		s32 moving = 0;
		for (s32 i = 0; i < burst.mNum; ++i) {
			PointPtclOne& particle = burst.mPtcls[i];
			if (particle.mFade > 0.f) {
				if ((particle.mFade -= 0.015f * frames) < 0.f)
					particle.mFade = 0.f;
				++moving;
			}
			particle.mAngle += particle.mAngularSpeed * frames;
		}
		if (!moving)
			burst.mState = 0;
	}
}

static inline CTexObj& PointTexture(CTexObj& texture, int id)
{
	texture.Init(&gGame.mTpl.mPalette->descriptorArray[id], 0);
	return texture;
}

static inline void DrawPointQuad(CTexObj& tex, u32 top, u32 bottom, f32 x, f32 y, f32 w, f32 h, f32 rotation)
{
	DrawGsTexturedQuad(&gGame.mGs, &tex, top, top, bottom, bottom, x, y, 0, w, h, 0, 0, rotation);
}

/**
 * @note Address: 0x800F1E58
 * @note Size: 0xE9C
 */
extern "C" void DrawPointParticleDisplay(PointPtcl* ptcl, f32 row)
{
	if (gGame.mMotionControlCamera.IsAction(4)) // that camera action hides the points
		return;
	PointDisplay& display = ptcl->display;
	PointBurst& burst     = ptcl->burst;
	XObj* player          = gGame.GetPlayer();
	CVec origin           = player->GetWorldPos();
	Vec jointOffset       = { 0, 0, 0 };
	jointOffset.y         = player->GetJointWorldPos("neck").y - origin.y;
	Vec offset            = jointOffset;
	offset.y += 4.5f;
	Vec half = offset;
	half.y *= .5f;
	Vec centerScreen;
	gGame.mMotionControlCamera.mCamera.Project(origin + half, &centerScreen);
	f32 centerX = centerScreen.x, centerY = centerScreen.y;
	f32 x, y;
	if (display.mAmount < 0) {
		Vec screen;
		gGame.mMotionControlCamera.mCamera.Project(origin + offset, &screen);
		x = screen.x;
		y = screen.y - 19.8f * row;
	}
	gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
	if (burst.mState) {
		f32 radius = 64;
		for (int i = 0; i < burst.mNum; ++i) {
			PointPtclOne& p = burst.mPtcls[i];
			if (!(p.mFade > 0 && p.mFade < 1))
				continue;
			if (display.mAmount >= 0) {
				x = centerX + 300 * std::sinf(p.mAngle);
				y = centerY + 300 * std::cosf(p.mAngle);
			}
			f32 phase = p.mFade;
			if (phase > 1)
				phase = 1;
			f32 alpha = std::sinf(PI * p.mFade); // strongest halfway through the fade
			if (alpha > 1)
				alpha = 1;
			f32 angle = PI * phase, arc = 1.5f * std::sinf(angle);
			f32 px = x + (centerX - x) * (1 - std::sinf(angle / 2)), py = y + (centerY - y) * (1 - std::sinf(angle / 2));
			if (p.mState > 0 || display.mAmount < 0) {
				f32 a  = (2 * PI / burst.mNum) * i;
				f32 tx = x + 200 * std::sinf(a), ty = y + 200 * std::cosf(a);
				px = x + (tx - x) * (1 - std::sinf(angle / 2));
				py = y + (ty - y) * (1 - std::sinf(angle / 2));
			}
			f32 dx = p.mSpeed * (arc * std::sinf(p.mAngle)), dy = p.mSpeed * (arc * std::cosf(p.mAngle));
			f32 shrink = 1 - std::sinf(angle / 2), rotation = PI * p.mAngle;
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
			if (p.mState > 0) { // a polygon with mState sides
				u32 color = p.mColor | (u8)(s32)(128 * alpha);
				DrawGsCircle(&gGame.mGs, p.mState, color, color, px + dx, py + dy, 0, (2 + radius) - shrink * radius,
				             (2 + radius) - shrink * radius, 0, 0, rotation);
			} else if (p.mState < 0) {
				CTexObj tex;
				if (p.mState == -1) { // texture 155, turned toward where it was last frame
					tex = PointTexture(gGame.mTpl.mTex, 155);
					if (p.mLastScreenX == px + dx && p.mLastScreenY == py + dy)
						rotation = p.mLastAngle;
					else
						rotation = (f32)atan2(p.mLastScreenX - (px + dx), p.mLastScreenY - (py + dy)) - .52359879f;
				} else if (p.mState == -2) {
					tex      = PointTexture(gGame.mTpl.mTex, 153);
					rotation = 0;
				} else if (p.mState == -3) {
					tex      = PointTexture(gGame.mTpl.mTex, 154);
					rotation = 0;
				}
				shrink /= 2;
				radius    = 44;
				u32 color = display.mAmount >= 0 ? (0xffffff00 | (u32)(200 * alpha)) : (0xff000000 | (u32)(128 * alpha));
				gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
				f32 size = (2 + radius) - shrink * radius;
				DrawPointQuad(tex, color, color, px + dx, py + dy, size, size, rotation);
				gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
				p.mLastScreenX = px + dx;
				p.mLastScreenY = py + dy;
				p.mLastAngle   = rotation;
			}
		}
		gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	}
	if (display.mState && ptcl->mType != 1) {
		Vec screen;
		gGame.mMotionControlCamera.mCamera.Project(origin + offset, &screen);
		x = screen.x;
		y = screen.y - 19.8f * row;
		gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
		CTexObj icon = PointTexture(gGame.mTpl.mTex, 128), digits = PointTexture(gGame.mTpl.mTex, 126);
		// the digit atlas is the digits 0-9 in a column
		PSMTXScale(digits.mTexMtx.mMtx[2], 1, .1f, 1);
		digits.mTexMtx.mDirty = TRUE;
		f32 digitWidth = 17.f, digitHeight = 22.f;
		for (int i = display.mCount - 1; i >= 0; --i) {
			const PointDigit& digit = display.digits[i];
			if (!(digit.fade > 0))
				continue;
			f32 px   = digitWidth * (display.mCount - 1 - i) + ((x + digitWidth * 0.5f) - display.mCount * digitWidth / 2);
			f32 py   = y;
			f32 fade = digit.fade;
			if (fade > 1)
				fade = 1;
			f32 rise = 8 * std::sinf(PI * fade), expand = 16 * std::cosf(PI * fade * 0.5f);
			if (display.mState == 3)
				expand = 0;
			u32 top = display.colors.mColor | (u8)(s32)(255 * fade), bottom = display.colors.mColor2 | (u8)(s32)(255 * fade);
			if (digit.glyph == 76) { // the icon
				DrawGsTexturedQuad(&gGame.mGs, &icon, (u8)(s32)(255 * fade), (u8)(s32)(255 * fade), (u8)(s32)(255 * fade),
				                   (u8)(s32)(255 * fade), px, py - rise, 0.0f, 1.2f * ((digitWidth + 2) + expand),
				                   (digitHeight + 2) + expand, 0.0f, 0.0f, 0.0f);
				DrawPointQuad(icon, top, bottom, px, py - rise, (digitWidth + 2) + expand, .8f * ((digitHeight + 2) + expand), 0);
			} else {
				PSMTXTrans(digits.mTexMtx.mMtx[0], 0, .1f * digit.glyph, 0);
				digits.mTexMtx.mDirty = TRUE;
				DrawPointQuad(digits, top, bottom, px, py - rise, (digitWidth + 2) + expand, (digitHeight + 2) + expand, 0);
			}
		}
		gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
	}
	gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
}

// the suit-change spiral's reset, the GameCube's UpdatePlayerSuitChange case-1 block
// factored into its own function; UpdatePlayerSuitChange calls it.
/**
 * @note Address: 0x800F2CF4
 * @note Size: 0x1B0
 */
extern "C" void fn_800F2CF4(SuitChangeEffect* trail)
{
	trail->active = TRUE;
	for (s32 i = 0; i < 2; ++i) {
		for (s32 j = 0; j < 10; ++j) {
			Vec position                = { 0.0f, 0.5f, 0.0f };
			trail->rings[i][j].position = position;
			trail->rings[i][j].scale    = 0.0f;
			trail->rings[i][j].color
			    = ((u32)(rand() % 156 + 100) << 24) | ((u32)(rand() % 156 + 100) << 16) | ((u32)(rand() % 156 + 100) << 8);
			trail->rings[i][j].angle = 0.0f;
		}
	}
	trail->rings[0][0].scale = 1.0f;
	trail->rings[0][0].angle = DEG2RAD * (rand() % 360);
	trail->rings[1][0].scale = 1.0f;
	trail->rings[1][0].angle = PI + trail->rings[0][0].angle;
}

// The scale sum is written trail->rings[i][j]: retail keeps a second ring pointer for it
// (the GameCube source's point[j].scale spelling merges both into one induction pointer on
// the Wii).
/**
 * @note Address: 0x800F2EA4
 * @note Size: 0x29C
 */
extern "C" void UpdateSpiralTrail(SuitChangeEffect* trail, u32 frames)
{
	if (trail->active != 0) {
		f32 total = 0.0f;
		for (int i = 0; i < 2; i++) {
			SuitParticle* point = trail->rings[i];
			for (int j = 9; j > 0; j--) { // the ring shifts down one slot
				point[j].position.x = point[j - 1].position.x;
				point[j].position.y = point[j - 1].position.y;
				point[j].position.z = point[j - 1].position.z;
				point[j].scale      = point[j - 1].scale;
				point[j].angle      = point[j - 1].angle;
			}
			// the head shrinks and rises until nothing is left
			if ((point[0].scale -= 0.02f * frames) <= 0.0f)
				point[0].scale = 0.0f;
			point[0].angle += DEG2RAD * 9.0f * frames;
			f32 sine            = sin(point[0].angle);
			point[0].position.x = point[0].scale * (15.0f * ((1.0f - point[0].scale) * sine));
			f32 cosine          = cos(point[0].angle);
			point[0].position.z = point[0].scale * (15.0f * ((1.0f - point[0].scale) * cosine));
			point[0].position.y += 0.3f * frames;
			for (int j = 0; j < 10; j++)
				total += trail->rings[i][j].scale;
		}
		if (total == 0.0f)
			trail->active = 0;
	}
}

// NONMATCHING: scheduling: f27/f28 (radius/angle) and r21-r23 renumber differently, the
// `center | alpha` or has its operands swapped, and the unnamed CVec and by-value Vec
// temporaries sit at other stack slots (as in UpdateSpiralTrail and the OX-menu draws).
// the GameCube's DrawSpiralTrail; on the Wii the render state is CGsRenderState and the
// SetupAll work is the three conditional Apply calls like the other draw units write them.
/**
 * @note Address: 0x800F3140
 * @note Size: 0x4A8
 */
extern "C" void DrawSpiralTrail(SuitChangeEffect* trail, const CVec& origin)
{
	if (!trail->active) {
		return;
	}

	gGame.mGs.mBillboardEnabled = 1;
	gGame.mGs.mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
	if (gGame.mGs.mCurRenderState != NULL) {
		gGame.mGs.mCurRenderState->Apply();
	}
	if (gGame.mGs.mCurTevStage != NULL) {
		gGame.mGs.mCurTevStage->Apply();
	}
	if (gGame.mGs.mCurChannel != NULL) {
		gGame.mGs.mCurChannel->Apply();
	}

	Vec top  = origin;
	f32 peak = 0.0f;
	for (s32 i = 0; i < 2; ++i) {
		for (s32 j = 0; j < 10; ++j) {
			if (trail->rings[i][j].scale > peak) {
				peak = trail->rings[i][j].scale;
			}
			if (trail->rings[i][j].position.y > top.y) {
				top.y = trail->rings[i][j].position.y;
			}
		}
	}

	f32 size = 15.0f * peak; // the halo at the trail's top

	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	Vec outerRotation = { 0.0f, 0.0f, 0.0f };
	DrawGsCircle(&gGame.mGs, 32, 0xFFFFFF00 | (u32)(64.0f * peak), 0xFFFFFF00, top.x, top.y, top.z, size, size, outerRotation.x,
	             outerRotation.y, outerRotation.z);
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
	Vec innerRotation = { 0.0f, 0.0f, 0.0f };
	DrawGsCircle(&gGame.mGs, 32, 0xFFFFFF00 | (u32)(255.0f * peak), 0xFFFFFF00, top.x, top.y, top.z, size, size, innerRotation.x,
	             innerRotation.y, innerRotation.z);

	for (s32 i = 0; i < 2; ++i) {
		for (s32 j = 0; j < 10; ++j) {
			// each point: a wide glow disc under a solid core
			Vec pos        = origin + trail->rings[i][j].position;
			f32 angle      = trail->rings[i][j].angle;
			f32 radius     = 4.0f * trail->rings[i][j].scale;
			const u32 edge = trail->rings[i][j].color;
			u32 center     = edge;
			center |= (u8)(s32)(255.0f * trail->rings[i][j].scale);
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_SRCALPHA, GX_LO_SET);
			Vec glowRotation = { 0.0f, 0.0f, 0.0f };
			glowRotation.z   = 4.0f * angle;
			DrawGsCircle(&gGame.mGs, 6, 0xFFFFFF20, 0xFFFFFF00, pos.x, pos.y, pos.z, 2.5f * radius, 2.5f * radius, glowRotation.x,
			             glowRotation.y, glowRotation.z);
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
			Vec coreRotation = { 0.0f, 0.0f, 0.0f };
			coreRotation.z   = 4.0f * angle;
			DrawGsCircle(&gGame.mGs, 3, center, edge, pos.x, pos.y, pos.z, radius, radius, coreRotation.x, coreRotation.y, coreRotation.z);
		}
	}
	gGame.mGs.mBillboardEnabled = 0;
}

// XObjChrBase's LoadFromPlacement (its vtable's _158): the same head-node block
// XObjChr::LoadFromPlacement keeps inline.
// NONMATCHING: identical instructions; only the string pool differs (top of the file)
/**
 * @note Address: 0x800F35E8
 * @note Size: 0x12C
 */
extern "C" BOOL fn_800F35E8(XObjChrBase* self, const CoordInfo& info)
{
	if (self->XObj::LoadFromPlacement(info)) {
		if (self->mObject.m_pScnMdl != NULL) {
			self->mHeadNodes[0] = self->GetResNode("second_null");
			self->mHeadNodes[1] = self->GetResNode("head_chn");
			self->mHeadNodes[2] = self->GetResNode("head_cap");
			self->mHeadNodes[3] = self->GetResNode("l_mabuta_down");
			self->mHeadNodes[4] = self->GetResNode("l_mabuta_up");
			self->mHeadNodes[5] = self->GetResNode("r_mabuta_down");
			self->mHeadNodes[6] = self->GetResNode("r_mabuta_up");
			self->mObject.m_pScnMdl->EnableScnObjCallbackExecOp(nw4r::g3d::ScnObj::EXECOP_CALC_WORLD);
		}
		return TRUE;
	}
	return FALSE;
}

// the eyelid rotation keyframes ExecCallbackA applies while the player blinks: down lid,
// then up lid, left eye then right eye, each indexed by XObjChr::mBlinkFrame.
// the values are bit-exact retail data; they read as designer-authored near-zero noise.
static Vec sBlinkRotLDown[11] = {
	{ -64.99999237060547f, 180.0f, 0.00003f },  { -32.45600128173828f, 180.0f, 0.00003f }, { 0.08800685f, 180.0f, 0.00003f },
	{ 0.08800685f, 180.0f, 0.00003f },          { 0.08800685f, 180.0f, 0.00003f },         { 0.08800685f, 180.0f, 0.00003f },
	{ 0.08800685f, 180.0f, 0.00003f },          { 0.08800685f, 180.0f, 0.00003f },         { -16.78667449951172f, 180.0f, 0.00003f },
	{ -48.125328063964844f, 180.0f, 0.00003f }, { -64.99999237060547f, 180.0f, 0.00003f },
};
static Vec sBlinkRotLUp[11] = {
	{ -64.9999771118164f, 0.0f, 0.000004f },   { -32.45599365234375f, 0.0f, 0.000004f }, { 0.08800685f, 0.0f, 0.000004f },
	{ 0.08800685f, 0.0f, 0.000004f },          { 0.08800685f, 0.0f, 0.000004f },         { 0.08800685f, 0.0f, 0.000004f },
	{ 0.08800685f, 0.0f, 0.000004f },          { 0.08800685f, 0.0f, 0.000004f },         { -16.786663055419922f, 0.0f, 0.000004f },
	{ -48.125343322753906f, 0.0f, 0.000004f }, { -64.9999771118164f, 0.0f, 0.000004f },
};
static Vec sBlinkRotRDown[11] = {
	{ -65.00001525878906f, 180.0f, -0.000013f },  { -32.45600891113281f, 180.0f, -0.000013f },
	{ 0.08799900114536285f, 180.0f, -0.000013f }, { 0.08799900114536285f, 180.0f, -0.000013f },
	{ 0.08799900114536285f, 180.0f, -0.000013f }, { 0.08799900114536285f, 180.0f, -0.000013f },
	{ 0.08799900114536285f, 180.0f, -0.000013f }, { 0.08799900114536285f, 180.0f, -0.000013f },
	{ -16.786680221557617f, 180.0f, -0.000013f }, { -48.12534713745117f, 180.0f, -0.000013f },
	{ -65.00001525878906f, 180.0f, -0.000013f },
};
static Vec sBlinkRotRUp[11] = {
	{ -64.9999771118164f, -0.000001f, 0.0f },   { -32.455989837646484f, -0.000001f, 0.0f }, { 0.08800685f, -0.000001f, 0.0f },
	{ 0.08800685f, -0.000001f, 0.0f },          { 0.08800685f, -0.000001f, 0.0f },          { 0.08800685f, -0.000001f, 0.0f },
	{ 0.08800685f, -0.000001f, 0.0f },          { 0.08800685f, -0.000001f, 0.0f },          { -16.786659240722656f, -0.000001f, 0.0f },
	{ -48.125328063964844f, -0.000001f, 0.0f }, { -64.9999771118164f, -0.000001f, 0.0f },
};

// the player character's ExecCallbackA: after the base handling it drives the head-cap
// and the four eyelid joints. head_cap gets a fixed nod rotation while an attachment is
// worn; each eyelid gets the blink keyframe at mBlinkFrame and hands the next joint id
// back to the CalcWorld walker.
// NONMATCHING: retail keeps the file's .data base in r28 and nodeId in r27, ours the other way
// round; the blink tables sit at other .data offsets (retail +0x1B88.., ours +0x2F0..), and the
// ResNode assert strings differ (retail's lbl_803068D8 spans 0x50 bytes of .data, our header's
// @STRING@ object 0x11). mOwner is read as
// self->mOwner at each site because retail rematerializes the load, and the blink tables
// are plain `static Vec` aggregates so they land in .data like retail's (math::VEC3's user
// ctor would force a dynamic-init .bss copy).
/**
 * @note Address: 0x800F3714
 * @note Size: 0x474
 */
extern "C" void fn_800F3714(XObjChrBase* self, nw4r::g3d::ChrAnmResult* pResult, nw4r::g3d::ResMdl mdl,
                            nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
	self->XObj::ExecCallbackA(pResult, mdl, pFuncObj);
	u16 nodeId = pFuncObj->GetCallbackNodeID();

	if (self->mHeadNodes[2].IsValid() && nodeId == self->mHeadNodes[2].GetID()) {
		if ((self->mOwner->GetAttachment() == 1 || self->mOwner->GetAttachment() == 3) && self->mOwner->mAttachmentRequest < 0) {
			switch (self->GetAnimId()) {
			case 0x814:
			case 0x817:
				break;
			default: {
				static nw4r::math::MTX33 sHeadRot(-0.0f, -0.970757f, 0.239911f, -0.0f, -0.239911f, -0.970757f, 1.0f, -0.0f, -0.0f);
				pResult->SetRotateMtx(&sHeadRot);
				break;
			}
			}
		}
		if (self->mOwner->mBlinkFrame < 0) {
			return;
		}
		if (self->mHeadNodes[3].IsValid()) {
			pFuncObj->SetCallbackNodeID(self->mHeadNodes[3].GetID());
		}
		return;
	}
	if (self->mHeadNodes[3].IsValid() && nodeId == self->mHeadNodes[3].GetID()) {
		pResult->SetRotateDeg((const nw4r::math::VEC3*)&sBlinkRotLDown[self->mOwner->mBlinkFrame]);
		if (self->mHeadNodes[4].IsValid()) {
			pFuncObj->SetCallbackNodeID(self->mHeadNodes[4].GetID());
		}
		return;
	}
	if (self->mHeadNodes[4].IsValid() && nodeId == self->mHeadNodes[4].GetID()) {
		pResult->SetRotateDeg((const nw4r::math::VEC3*)&sBlinkRotLUp[self->mOwner->mBlinkFrame]);
		if (self->mHeadNodes[5].IsValid()) {
			pFuncObj->SetCallbackNodeID(self->mHeadNodes[5].GetID());
		}
		return;
	}
	if (self->mHeadNodes[5].IsValid() && nodeId == self->mHeadNodes[5].GetID()) {
		pResult->SetRotateDeg((const nw4r::math::VEC3*)&sBlinkRotRDown[self->mOwner->mBlinkFrame]);
		if (self->mHeadNodes[6].IsValid()) {
			pFuncObj->SetCallbackNodeID(self->mHeadNodes[6].GetID());
		}
		return;
	}
	if (self->mHeadNodes[6].IsValid() && nodeId == self->mHeadNodes[6].GetID()) {
		pResult->SetRotateDeg((const nw4r::math::VEC3*)&sBlinkRotRUp[self->mOwner->mBlinkFrame]);
	}
}

// the player's ExecCallbackB: walks the head chain. The walk opens at second_null,
// second_null hands to head_chn; at head_chn the node's matrix gets the scene-camera
// aim rotation concatenated on -- the head aim while either of its axes is snapped,
// the eye aim only when the head aim is fully released -- then hands to head_cap.
// an aim record is free to steer only while neither axis holds a snap count; retail
// evaluates the pair test through a call-shaped accessor (materializes the record
// pointer and the bool) -- a plain `mSnap[0]==0 && mSnap[1]==0` fold loses both
static inline bool AimFree(const XObjScnCamInitRec* rec)
{
	return rec->mSnap[0] == 0 && rec->mSnap[1] == 0;
}
// NONMATCHING: instruction-identical stream (187 insns); the residue is
// register coloring in the aim-record evaluation (retail: player r5, record base r6,
// snap0 cached in r7, bool in r3 -- ours r6, r7, r5, r4) plus the ResNode assert strings on
// the Panic calls (retail's lbl_803068D8 spans 0x50 bytes of .data, our header's @STRING@ 0x11).
/**
 * @note Address: 0x800F3B88
 * @note Size: 0x2EC
 */
extern "C" void fn_800F3B88(XObjChrBase* self, nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl,
                            nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
	self->XObj::ExecCallbackB(pManip, mdl, pFuncObj);
	u16 nodeId = pFuncObj->GetCallbackNodeID();

	if (nodeId == 0) {
		pFuncObj->SetCallbackNodeID(self->mHeadNodes[0].GetID());
		return;
	}
	if (nodeId == self->mHeadNodes[0].GetID()) {
		pFuncObj->SetCallbackNodeID(self->mHeadNodes[1].GetID());
		return;
	}
	if (nodeId != self->mHeadNodes[1].GetID()) {
		return;
	}

	XObjChr* player            = self->mOwner;
	XObjScnCamInitRec* headAim = &player->mHeadAimRecord;
	if (!AimFree(headAim) || !AimFree(&player->mEyeAimRecord)) {
		XObjScnCamInitRec* aim;
		if (!AimFree(headAim)) {
			aim = headAim;
		} else {
			XObjScnCamInitRec* eyeAim = &player->mEyeAimRecord;
			if (!AimFree(eyeAim)) {
				aim = eyeAim;
			}
		}
		self->GetResNode(nodeId);
		nw4r::math::MTX34 m;
		Mtx rotY;
		Mtx rotZ;
		pManip->GetMtx(m);
		PSMTXRotRad(rotY, 'y', aim->mRotation.mValue.y);
		PSMTXRotRad(rotZ, 'z', aim->mRotation.mValue.x);
		PSMTXConcat(m, rotY, m);
		PSMTXConcat(m, rotZ, m);
		pManip->SetMtx(m);
	}
	if (self->mHeadNodes[2].IsValid()) {
		pFuncObj->SetCallbackNodeID(self->mHeadNodes[2].GetID());
	}
}

/**
 * @note Address: 0x800F3E74
 * @note Size: 0x14
 */
void XObjChrBase::vf28C(BOOL hide)
{
	m_9C8 = hide != 0;
	fn_800F3E9C(this, hide != 0);
}

/**
 * @note Address: 0x800F3E88
 * @note Size: 0x14
 */
void XObjChrBase::vf290(BOOL hide)
{
	m_9C9 = hide != 0;
	fn_800F403C(this, hide != 0);
}

/**
 * @note Address: 0x800F3E9C
 * @note Size: 0x1A0
 */
extern "C" void fn_800F3E9C(XObj* self, BOOL hide)
{
	if (self->mObject.m_pScnMdl != NULL) {
		const char* nodeNames[] = {
			"head",          "head_cap",    "L_eye", "l_mabuta_down", "l_mabuta_up", "R_eye",
			"r_mabuta_down", "r_mabuta_up", "neck",  "body_model",    "koshi_model", NULL,
		};
		const bool visible = !hide;
		for (const char** p = nodeNames; *p != NULL; p++) {
			if (!self->GetResNode(*p).IsValid()) {
				continue;
			}
			nw4r::g3d::ResNode node = self->GetResNode(*p);
			nw4r::g3d::ScnMdl::CopiedVisAccess access(self->mObject.m_pScnMdl, node.GetID());
			if (access.IsValid()) {
				access.SetVisibilityEx(visible);
			} else {
				node.SetVisibility(visible);
			}
		}
	}
}

/**
 * @note Address: 0x800F403C
 * @note Size: 0x170
 */
extern "C" void fn_800F403C(XObj* self, BOOL hide)
{
	if (self->mObject.m_pScnMdl != NULL) {
		const char* nodeNames[] = {
			"l_upperarm", "l_lowerarm", "l_hand", "l_finger_down", "l_finger_up", NULL,
		};
		const bool visible = !hide;
		for (const char** p = nodeNames; *p != NULL; p++) {
			if (!self->GetResNode(*p).IsValid()) {
				continue;
			}
			nw4r::g3d::ResNode node = self->GetResNode(*p);
			nw4r::g3d::ScnMdl::CopiedVisAccess access(self->mObject.m_pScnMdl, node.GetID());
			if (access.IsValid()) {
				access.SetVisibilityEx(visible);
			} else {
				node.SetVisibility(visible);
			}
		}
	}
}

// the dresses' ExecCallback selector: 4 replays the stored hide flags, anything else
// does nothing
/**
 * @note Address: 0x800F41AC
 * @note Size: 0x44
 */
extern "C" void fn_800F41AC(XObjDress* self, s32 op)
{
	if (op == 4) {
		fn_800F3E9C(self, self->m_9C8);
		fn_800F403C(self, self->m_9C9);
	}
}

/**
 * @note Address: 0x800F41F0
 * @note Size: 0x90
 */
void XObjDressOpt::ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
	XObj::ExecCallbackB(pManip, mdl, pFuncObj);
	if (pFuncObj->GetCallbackNodeID() == 0) {
		nw4r::math::MTX34 m;
		PSMTXCopy(mOwner->GetWorldMtx("head"), m);
		pManip->SetMtx(m);
	}
}

// _210, resumes his own actor, the two sound slots of each popper shot and the charge's
// two; the same GetHandle-and-recheck idiom AnimSfx::Resume uses
// NONMATCHING: instruction multiset, control flow and call set all match; retail
// colours the actor slot r24 and keeps `this` in r31, folding the popper's +0xD50 into each
// member offset -- the original header declared `XActPopper mPopper`, our opaque XAction slot
// forces the cast, and MWCC CSEs it into a register instead. Register/schedule residue.
/**
 * @note Address: 0x800F4280
 * @note Size: 0x28C
 */
void XObjChr::ResumeSounds(f32 fade)
{
	s32 i, j;

	if (mActor[0].GetHandle() != NULL) {
		CSound3DActor* actor = mActor[0].mActor;
		if (actor != NULL) {
			actor->mHandle.Resume(gRefreshRate * fade);
		}
	}
	for (i = 0; i < 10; i++) {
		for (j = 0; j < 2; j++) {
			if (mPopper.mShots.mShot[i].mSfxActors[j].GetHandle() != NULL) {
				CSound3DActor* actor = mPopper.mShots.mShot[i].mSfxActors[j].mActor;
				if (actor != NULL) {
					actor->mHandle.Resume(gRefreshRate * fade);
				}
			}
		}
	}
	for (j = 0; j < 2; j++) {
		if (mPopper.mCharge.mSfxActors[j].GetHandle() != NULL) {
			CSound3DActor* actor = mPopper.mCharge.mSfxActors[j].mActor;
			if (actor != NULL) {
				actor->mHandle.Resume(gRefreshRate * fade);
			}
		}
	}
}

// _20C, the PauseSounds counterpart: pauses the same three sets of sound slots
// NONMATCHING: same register/schedule residue as ResumeSounds above -- identical
// instruction multiset and control flow, different callee-saved colouring around the
// popper base and the int-conversion constant.
/**
 * @note Address: 0x800F450C
 * @note Size: 0x28C
 */
void XObjChr::PauseSounds(f32 fade)
{
	s32 i, j;

	if (mActor[0].GetHandle() != NULL) {
		CSound3DActor* actor = mActor[0].mActor;
		if (actor != NULL) {
			actor->mHandle.Pause(gRefreshRate * fade);
		}
	}
	for (i = 0; i < 10; i++) {
		for (j = 0; j < 2; j++) {
			if (mPopper.mShots.mShot[i].mSfxActors[j].GetHandle() != NULL) {
				CSound3DActor* actor = mPopper.mShots.mShot[i].mSfxActors[j].mActor;
				if (actor != NULL) {
					actor->mHandle.Pause(gRefreshRate * fade);
				}
			}
		}
	}
	for (j = 0; j < 2; j++) {
		if (mPopper.mCharge.mSfxActors[j].GetHandle() != NULL) {
			CSound3DActor* actor = mPopper.mCharge.mSfxActors[j].mActor;
			if (actor != NULL) {
				actor->mHandle.Pause(gRefreshRate * fade);
			}
		}
	}
}

// NONMATCHING: GetFloorCenterOffset and GetFloorExtent are expanded as in retail; the
// instructions are the same, retail loads the two literals and the vtable later
/**
 * @note Address: 0x800F4798
 * @note Size: 0x130
 */
extern "C" f32 fn_800F4798(XObj* self)
{
	return self->GetScale()->x * (GetFloorCenterOffset(&self->mFloors, 0).y + GetFloorExtent(&self->mFloors, 0).y);
}
