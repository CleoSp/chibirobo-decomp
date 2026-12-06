#include "game/xchr.h"
#include "game/cgame.h"
#include "game/csound.h"
#include "game/globals.h"
#include "game/gmath.h"
#include "game/stagedata.h"
#include "game/video.h"
#include <dolphin/pad.h>

extern "C" {
void fn_800C17BC(XActPopperCharge* charge);
u8 fn_800B517C(CGame* game);
bool IsEventScriptActive(const CGame* game);
void fn_800B556C(XObjChr* player);
void fn_800B504C(CGame* game, const void* script, void* context, u32 first, u32 second);
bool fn_800B2048(const XObj* object);
bool fn_800B2250(const XObj* object);
bool fn_800B2014(const XObj* object);
bool fn_800B2164(const XObj* object);
bool fn_800B21B8(const XObj* object);
s32 fn_800B24DC(const XObj* object);
u8 fn_800B1E0C(void* action, const Vec* position, CXObj* object);
void fn_800B21EC(XObjChr* player);
u8 fn_800B1B24(XObjChr* player);
void fn_800D7B18(XObjCopter* object);
void fn_800D6340(XObjRadar* object);
u8 fn_800D749C(XObjPopper* object);
BOOL fn_800B4F28(const Vec* a, const Vec* b);
Vec fn_800B4F68(void* object, HSD_JObj* joint);
HSD_JObj* fn_800B2764(const CJObj* object, s32 depth, s32* path);
f32 fn_800B20CC(const Vec* from, const Vec* to);
BOOL fn_800A2E54(XObj* object);
void fn_800D4368(XActLift* action, const CPadOne* pad, f32* movement);
void fn_800CE120(XActHang* action, const CPadOne* pad, f32* movement);
void fn_800CBDB4(XActJump* action, void* pad, f32* movement);
void fn_800C9C70(XActLadder* action, const CPadOne* pad, f32* movement);
void fn_800C7AC4(XActRope* action, const CPadOne* pad, f32* movement);
void fn_800C56D4(XActPush* action, const CPadOne* pad, f32* movement);
void fn_800C4468(XActTumble* action, const CPadOne* pad, f32* movement);
void fn_800C1610(XActPopper* action, void* pad, f32* movement);
void fn_800BFC04(XActRadar* action, void* pad, f32* movement);
void fn_80097B50(XObjChrMenu* menu, u32 frames);
void fn_80096B90(OXMenu* menu, u32 frames);
extern s32 lbl_80660000;
}

enum AttachmentChangeStep {
	ATTACHMENT_CHANGE_BEGIN    = 0,
	ATTACHMENT_CHANGE_PUT_AWAY = 10,
	ATTACHMENT_CHANGE_LOAD     = 15,
	ATTACHMENT_CHANGE_EQUIP    = 20,
	ATTACHMENT_CHANGE_FINISH   = 30,
};

/**
 * @note Address: 0x800B31B8
 * @note Size: 0x414
 */
extern "C" void fn_800B31B8(XObjChr* player, f32* movement)
{
	if (player->mAttachmentRequest < 0)
		return;

	XActLift& lift = player->mLift;
	if (player->mAttachmentStep == ATTACHMENT_CHANGE_BEGIN) {
		if (fn_800B1B24(player))
			fn_800B21EC(player);

		switch (player->mAttachment) {
		case ATTACHMENT_COPTER:
			player->mCopter.mState = XActCopter::CLOSE;
			break;
		case ATTACHMENT_POPPER:
			player->mPopper.mState = XActPopper::PUT_AWAY;
			fn_800C17BC(&player->mPopper.mCharge);
			break;
		case ATTACHMENT_RADAR:
			player->mRadar.mState = XActRadar::CLOSE;
			break;
		case ATTACHMENT_TOOTHBRUSH:
		case ATTACHMENT_SPOON:
		case ATTACHMENT_MUG:
		case ATTACHMENT_SQUIRTER:
		case ATTACHMENT_CLEAR_SLOT:
			lift.mState = 19;
			break;
		default:
			if (fn_800D4F0C(&lift) || fn_800D4E30(&lift) || fn_800D4D54(&lift) || fn_800D4C78(&lift))
				lift.mState = 19;
			break;
		}
		player->mAttachmentStep = ATTACHMENT_CHANGE_PUT_AWAY;
	}

	if (player->mAttachmentStep == ATTACHMENT_CHANGE_PUT_AWAY && player->mCopter.mState == XActCopter::IDLE
	    && player->mPopper.mState == XActPopper::IDLE && player->mRadar.mState == XActRadar::IDLE && lift.mState == 0) {
		if (player->mAttachmentAnim.mLoading == 0) {
			player->mAttachment     = player->mAttachmentRequest;
			player->mAttachmentStep = ATTACHMENT_CHANGE_LOAD;
			player->mAttachmentAnim.Release();
		}
		if (fn_800B9758(player))
			player->mAttachmentStep = ATTACHMENT_CHANGE_EQUIP;
	} else if (player->mAttachmentStep == ATTACHMENT_CHANGE_LOAD) {
		if (fn_800B9758(player))
			player->mAttachmentStep = ATTACHMENT_CHANGE_EQUIP;
	}

	if (player->mAttachmentStep == ATTACHMENT_CHANGE_EQUIP) {
		const s32 toolState = player->mAttachmentScriptUse ? 24 : 20;
		switch (player->mAttachmentRequest) {
		case ATTACHMENT_COPTER:
			player->mCopter.mState = XActCopter::OPEN;
			break;
		case ATTACHMENT_POPPER:
			player->mPopper.mState = XActPopper::DRAW;
			break;
		case ATTACHMENT_RADAR:
			player->mRadar.mState = XActRadar::OPEN;
			break;
		case ATTACHMENT_TOOTHBRUSH:
			lift.mState = toolState;
			lift._48    = 16;
			break;
		case ATTACHMENT_SPOON:
			lift.mState = toolState;
			lift._48    = 21;
			break;
		case ATTACHMENT_MUG:
			lift.mState = toolState;
			lift._48    = 22;
			break;
		case ATTACHMENT_SQUIRTER:
			lift.mState = toolState;
			lift._48    = 56;
			break;
		case ATTACHMENT_CLEAR_SLOT:
			player->mAttachment = ATTACHMENT_NONE;
			break;
		}
		player->mAttachmentStep      = ATTACHMENT_CHANGE_FINISH;
		player->mAttachmentScriptUse = FALSE;
	} else if (player->mAttachmentStep == ATTACHMENT_CHANGE_FINISH && player->mCopter.mState == XActCopter::IDLE
	           && player->mPopper.mState == XActPopper::IDLE && player->mRadar.mState == XActRadar::IDLE) {
		player->mAttachmentRequest     = -1;
		player->mAttachmentStep        = ATTACHMENT_CHANGE_BEGIN;
		player->mAttachmentScriptUse   = FALSE;
		player->mDeferredContactAction = player->mPendingContactAction;
		player->mPendingContactAction  = 0;
	}

	*movement = 0.0f;
}

static inline bool CanStartGroundAction(const XObjChr& player)
{
	return (player.mLift.mState == 0 || player.mLift.mState == 4) && player.mHang.mState == 0 && player.mJump.mState == 0
	    && player.mLadder.mState == 0 && player.mRope.mState == 0 && player.mPush.mState == 0 && player.mTumble.mState == 0
	    && player.mCopter.mState == XActCopter::IDLE && player.mPopper.mState == XActPopper::IDLE
	    && player.mRadar.mState == XActRadar::IDLE;
}

static inline void StartObjectEvent(CGame& game, XObj* object)
{
	const void* script = object->vf128();
	fn_800B504C(&game, script, object, -1, -1);
}

static inline void StartLift(XObjChr* player, XObj* object)
{
	if (fn_800B1B24(player))
		fn_800B21EC(player);
	player->mLift.SetState(1, object);
	player->mLift._24 = 0;
}

static inline s32 ClimbDirection(XObjChr* player, XObj* object, s32 contact, bool ladder)
{
	if (object->_784 != 0)
		return 0;
	if (contact == player->mSupportIndices[0]) {
		const f32 angle = WrapAngle(player->mMoveRotate.y - object->mMoveRotate.y);
		return angle <= HALF_PI || angle >= 3.0f * HALF_PI ? -1 : 0;
	}
	if (object->_780 > player->_77C && (!ladder || fn_800B1E0C(&player->mLadder, &player->mMoveTranslate, object)))
		return 1;
	return 0;
}

static inline void StartClimb(XObjChr* player, XAction& action, XObj* object, s32 direction, s32 mode, s32 pending)
{
	if (direction == 0)
		return;
	if (mode == 1) {
		player->mDeferredContactAction = 0;
		player->mPendingContactAction  = pending;
		fn_800B556C(player);
	} else if (mode == 2) {
		if (fn_800B1B24(player))
			fn_800B21EC(player);
		action.SetState(direction > 0 ? 1 : 2, object);
	}
	fn_800BADAC(player);
}

#if defined(VERSION_JP)
static inline void StartLowFloorAction(XObjChr* player, XObj* object)
{
	const f32 height = Abs(object->_780 - player->mMoveTranslate.y);
	if (height == 0.0f || !(lbl_8025C400.mStatus.mFlags & 0x0000080000000000ULL))
		return;
	if (height >= 12.0f && height <= 12.5f) {
		if (fn_800B1B24(player))
			fn_800B21EC(player);
		player->mHang.SetState(1, object);
		return;
	}

	s32 state;
	if (height <= 4.0f)
		state = XActJump::LOW_STEP_START;
	else if (height <= 8.0f)
		state = XActJump::MID_STEP_START;
	else if (height <= 12.5f)
		state = XActJump::HIGH_STEP_START;
	else
		return;

	if (fn_800B1B24(player))
		fn_800B21EC(player);
	player->mJump.SetState(state, object);
}
#endif

static inline s32 ClimbAttachmentMode(const XObjChr& player, s32 attachment)
{
	switch (attachment) {
	case ATTACHMENT_COPTER:
	case ATTACHMENT_POPPER:
	case ATTACHMENT_RADAR:
		if (player.mPoweredAttachmentClimbMode == 1 || player.mPoweredAttachmentClimbMode == 2)
			return player.mPoweredAttachmentClimbMode;
		return 0;
	case ATTACHMENT_TOOTHBRUSH:
	case ATTACHMENT_SPOON:
	case ATTACHMENT_SQUIRTER:
	case ATTACHMENT_CLEAR_SLOT:
		return player.mHandToolClimbMode == 1 ? 1 : 0;
	case ATTACHMENT_MUG:
		return 0;
	default:
		return 2;
	}
}

static inline void TryContactAction(XObjChr* player, CGame& game, const CPadOne& pad)
{
	const s32 attachment = player->GetAttachment();
	if (game.mStatus.mFlags & 0x400ULL || attachment < ATTACHMENT_NONE || attachment > ATTACHMENT_CLEAR_SLOT)
		return;

	const bool pressed = (pad.mTrigger & PAD_BUTTON_A) && !(game.mStatus.mFlags & 0x500ULL) && player->mAttachmentRequest < 0;
	if (pressed && player->mCarryContactPlacement >= 0) {
		XObj* object = game.GetObject(player->mCarryContactPlacement);
		if (object->mStatus.mFlags & 0x0000010000000000ULL)
			StartObjectEvent(game, object);
		return;
	}
	if (!pressed && !(player->mProbeContact >= 0 && player->mProbeContact == player->_9CC) && !player->mDeferredContactAction)
		return;
	player->mDeferredContactAction = 0;

	const s32 contact       = player->_9CC;
	const s32 support       = player->mSupportIndices[0];
	const s32 scriptContact = player->mScriptContact;
	XActLift& lift          = player->mLift;
	if (attachment == ATTACHMENT_NONE && scriptContact >= 0) {
		XObj* object = game.GetObject(scriptContact);
		if (scriptContact != support) {
			if (fn_800B2048(object)) {
				if ((lift.mState == 0 || lift.mState == 4) && object->_77C > player->mMoveTranslate.y + 1.0f) {
					StartLift(player, object);
					return;
				}
			} else if (object->mStatus.mFlags & 0x0000010000000000ULL) {
				StartObjectEvent(game, object);
				return;
			}
		} else if (contact == scriptContact && (object->mStatus.mFlags & 0x0000010000000000ULL)
		           && !(object->mStatus.mFlags & 0x0000100000000000ULL) && (s16)fn_800B24DC(object) != 8) {
			StartObjectEvent(game, object);
			return;
		}
	}

	if ((lift.mState != 0 && lift.mState != 4) || contact < 0)
		return;

	XObj* object = game.GetObject(contact);
	if (attachment == ATTACHMENT_NONE && fn_800B2048(object) && contact != support && object->_77C > player->mMoveTranslate.y + 1.0f) {
		StartLift(player, game.GetObject(player->_9CC));
	} else if (attachment == ATTACHMENT_NONE && fn_800B2250(object)) {
#if defined(VERSION_JP)
		StartLowFloorAction(player, object);
#endif
	} else if (fn_800B21B8(object)) {
		const s32 direction = ClimbDirection(player, object, contact, true);
		StartClimb(player, player->mLadder, object, direction, ClimbAttachmentMode(*player, attachment), 1);
	} else if (fn_800B2164(object)) {
		const s32 direction = ClimbDirection(player, object, contact, false);
		StartClimb(player, player->mRope, object, direction, ClimbAttachmentMode(*player, attachment), 2);
	}

#if defined(VERSION_JP)
	if (game.mStatus.mFlags & 0x0000080000000000ULL)
		return;
#endif
	if (CanStartGroundAction(*player) && (lift.mState != 4 || fn_800D4FE8(&lift)) && fn_800B2014(object)
	    && player->_9CC != player->mSupportIndices[0]) {
		if (fn_800B1B24(player))
			fn_800B21EC(player);
		fn_800BADAC(player);
		player->mPush.SetState(XActPush::GRABBING, object);
		player->mPush._24 = XActPush::STOP_TRACKING;
	}
}

static inline void TryAttachmentAction(XObjChr* player, CGame& game, const CPadOne& pad, f32& movement)
{
	if (IsEventScriptActive(&game) || game.mStatus.mFlags & 0x400ULL || player->mAttachmentRequest >= 0 || !CanStartGroundAction(*player))
		return;

	const bool pressed = (pad.mTrigger & PAD_BUTTON_A) != 0;
	const bool blocked = (game.mStatus.mFlags & 0x100ULL) != 0;
	XActLift& lift     = player->mLift;

	switch (player->mAttachment) {
	case ATTACHMENT_NONE:
		if (blocked)
			break;
		if (player->mPlug._D3C != 0) {
			if ((pad.mTrigger & (PAD_BUTTON_A | PAD_BUTTON_B)) && lift.mPlugEventObject != NULL) {
				StartObjectEvent(game, lift.mPlugEventObject);
				fn_800BADAC(player);
				movement = 0.0f;
			}
		} else if (lift.mState == 0 && player->mProbeContact < 0 && (pad.mButton & PAD_BUTTON_A)) {
			player->_A18 |= 0x80;
		}
		break;
	case ATTACHMENT_COPTER:
		if (pressed && !blocked) {
			player->mCopter.mState = XActCopter::GLIDE;
			player->SetAnim(0x27, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			fn_800D7B18(&player->mCopterObj);
			fn_800BADAC(player);
		}
		break;
	case ATTACHMENT_POPPER:
		if (pressed) {
			player->mPopper.mState = XActPopper::QUICK_SHOT;
			player->mMoveRotate.mTarget.Set(player->mMoveRotate);
		}
		break;
	case ATTACHMENT_RADAR:
		if (pressed && !blocked) {
			player->mRadar.mState = XActRadar::START_SCAN;
			fn_800D6340(&player->mRadarObj);
		}
		break;
	case ATTACHMENT_TOOTHBRUSH:
		if (lift.mState != 0 && fn_800D4F0C(&lift) && pressed && !blocked)
			lift.mState = 27;
		break;
	case ATTACHMENT_SPOON:
		if (lift.mState != 0 && fn_800D4E30(&lift) && pressed && !blocked && player->mAnimId != 0x8AE)
			lift.mState = 29;
		break;
	case ATTACHMENT_MUG:
		if (lift.mState != 0 && fn_800D4D54(&lift) && pressed && !blocked)
			lift.mState = 31;
		break;
	case ATTACHMENT_SQUIRTER:
		if (lift.mState != 0 && fn_800D4C78(&lift) && pressed && !blocked)
			lift.mState = 35;
		break;
	}
}

static inline void UpdatePlugPress(XObjChr* player, const CPadOne& pad, u32 frames)
{
	if (!(player->_A18 & 0x80)) {
		player->mPlugPressFrames  = 0;
		player->mPlugPressStarted = FALSE;
		return;
	}

	if (player->mPlugPressStarted) {
		player->mPlugPressFrames += frames;
	} else {
		player->mPlugPressFrames  = 0;
		player->mPlugPressStarted = (pad.mTrigger & PAD_BUTTON_A) != 0;
	}

	bool start        = false;
	bool checkedDelay = false;
	if (player->_A18 & 2) {
		const f32 delay = FRAME_RATE * ((s32)GetInteractionParameter(3) / 100.0f);
		checkedDelay    = player->mPlugPressFrames >= delay;
		start           = checkedDelay && player->mPlugPressStarted;
	}

	if (!checkedDelay) {
		if (player->_A18 & 1) {
			s32 jointIndex   = lbl_80660000;
			HSD_JObj* joint  = fn_800B2764(&player->mPlug, 1, &jointIndex);
			const Vec handle = fn_800B4F68(player, joint);
			const f32 angle  = WrapAngle(player->mMoveRotate.y - fn_800B20CC(&player->mMoveTranslate, &handle));
			start            = (angle < HALF_PI || angle > 3.0f * HALF_PI) && player->mPlugPressStarted;
		} else if (!(player->_A18 & 2)) {
			start = true;
		}
	}

	if (start) {
		player->mLift.SetState(1, &player->mPlug);
		player->mLift._24        = 0;
		player->mPlugPressFrames = 0;
	}
}

static inline bool CanRunZButtonScript(const XObjChr& player)
{
	return (player.mLift.mState == 0 || player.mLift.mState == 4) && (player.mHang.mState == 0 || player.mHang.mState == 5)
	    && player.mJump.mState == 0 && (player.mLadder.mState == 0 || player.mLadder.mState == 5)
	    && (player.mRope.mState == 0 || player.mRope.mState == 5) && (player.mPush.mState == 0 || player.mPush.mState == 2)
	    && player.mTumble.mState == 0 && player.mCopter.mState == XActCopter::IDLE && player.mPopper.mState == XActPopper::IDLE
	    && player.mRadar.mState == XActRadar::IDLE;
}

static inline void UpdateContactProbe(XObjChr* player, CGame& game)
{
	if (player->mProbeContact < 0)
		return;

	bool clear        = IsEventScriptActive(&game) || (game.mStatus.mFlags & 0x400ULL) || !CanStartGroundAction(*player);
	const s32 contact = player->_9CC;
	if (!clear && contact >= 0) {
		if (contact != player->mSupportIndices[0])
			clear = true;
		else if (player->mProbeContact == contact && player->mProbeFloor == game.GetObject(contact)->_784)
			clear = true;
	}

	XObj* object = game.GetObject(player->mProbeContact);
	if (!fn_800A2E54(object) || !(object->mStatus.mFlags & 0x10000ULL)
	    || fn_800B4F28(&player->mProbeObjectPosition, &object->mMoveTranslate))
		clear = true;

	if (clear) {
		player->mProbeContact    = -1;
		player->mContactDistance = 2.0f;
	}
}

/**
 * @note Address: 0x800B35CC
 * @note Size: 0x195C
 */
extern "C" f32 fn_800B35CC(XObjChr* player, u32 frames)
{
	if (player->_980.mFlags & 0x80000000U)
		return 0.0f;

	f32 movement = -1.0f;
	CGame& game  = lbl_8025C400;
	CPadOne& pad = *reinterpret_cast<CPadOne*>(player->mPad);
	if (fn_800B517C(&game) && !IsEventScriptActive(&game) && (player->_980.mFlags & 0x20000000U) && CanStartGroundAction(*player)) {
		CPad shared(0);
		if (game._8580 == 0) {
			if ((shared.mPad->mTrigger & PAD_BUTTON_X) && !(shared.mPad->mButton & PAD_BUTTON_START)
			    && (game.mStatus.mFlags & 0x0000800000000000ULL) && player->mAttachmentRequest < 0) {
				if (game.mStatus.mFlags & 0x100ULL)
					fn_8001E904((CSound*)&game.mSound, 0x85, 255);
				else
					fn_800B558C(player);
			} else if (player->GetAttachment() != ATTACHMENT_NONE && (pad.mTrigger & PAD_BUTTON_B) && !(pad.mButton & PAD_BUTTON_START)
			           && !(game.mStatus.mFlags & 0x100ULL) && player->mAttachmentRequest < 0) {
				fn_800B556C(player);
				return 0.0f;
			}
		}
		TryContactAction(player, game, pad);
		TryAttachmentAction(player, game, pad, movement);
	}

	UpdatePlugPress(player, pad, frames);
	if (player->GetAttachment() == ATTACHMENT_POPPER && !IsEventScriptActive(&game)
	    && (player->mPopper.mState == XActPopper::QUICK_SHOT || player->mPopper.mState == XActPopper::WAIT_FOR_SHOT)
	    && fn_800D749C(&player->mPopperObj) && (pad.mTrigger & PAD_BUTTON_A)) {
		player->mPopper.mState = XActPopper::REPEAT_SHOT;
	}

	const u32 zButton = 0x10;
	if ((pad.mTrigger & zButton) && !IsEventScriptActive(&game) && !(game.mStatus.mFlags & 0x520ULL) && player->mAttachmentRequest < 0
	    && CanRunZButtonScript(*player)) {
		fn_800B504C(&game, GetStageZButtonScript(), NULL, -1, -1);
	}

	UpdateContactProbe(player, game);
	fn_800D4368(&player->mLift, &pad, &movement);
	fn_800CE120(&player->mHang, &pad, &movement);
	fn_800CBDB4(&player->mJump, &pad, &movement);
	fn_800C9C70(&player->mLadder, &pad, &movement);
	fn_800C7AC4(&player->mRope, &pad, &movement);
	fn_800C56D4(&player->mPush, &pad, &movement);
	fn_800C4468(&player->mTumble, &pad, &movement);
	fn_800C361C(&player->mCopter, &pad, &movement);
	fn_800C1610(&player->mPopper, &pad, &movement);
	fn_800BFC04(&player->mRadar, &pad, &movement);
	fn_800B31B8(player, &movement);
	fn_80097B50(&player->mMenu, frames);
	fn_80096B90(&player->mOXMenu, frames);
	return movement == -1.0f ? 1.0f : movement;
}
