#include "Version.h"
#include "game/hsd_jobj.h"
#include "game/ut.h"
#include "game/cgame.h"
#include "game/xchr.h"
#include "game/xobjflags.h"
#include "sysdolphin/controller.h"
#include "game/gmath.h"

extern "C" double sin(double x);
extern "C" double cos(double x);
extern "C" double atan2(double y, double x);

extern "C" s32 fn_8001E6C8(void* obj, s32 id);
extern "C" void fn_8001E904(void* obj, s32 id, s32 arg);

// frame of the first aobj on the jobj or below it
static inline f32 GetAnimFrame(HSD_JObj* jobj)
{
	HSD_AObj* aobj;

	if (jobj == NULL) {
		aobj = NULL;
	} else if ((aobj = fn_801908F8(jobj)) != NULL) {
	} else if ((aobj = fn_801905D4(jobj)) != NULL) {
	} else if ((aobj = fn_801902C4(jobj)) != NULL) {
	} else {
		aobj = NULL;
	}
	if (aobj != NULL) {
		return HSD_AObjGetCurrentFrame(aobj);
	}
	return 0.0f;
}

enum TrashState {
	TrashAwaitInput   = 0,
	TrashAwaitTurn    = 1,
	TrashAwaitRelease = 2,
	TrashInFlight     = 3,
	TrashBounce       = 10,
	TrashFinished     = 99,
};

enum TrashResult {
	TrashPending   = 0,
	TrashScored    = 2,
	TrashMissed    = 3,
	TrashCancelled = 4,
};

static XObj* trashTarget;
static s32 trashStackNum;
static f32 trashStackScale;
static XObj* trashObj;
static s32 trashState;
static Vec trashPos;
static Vec trashDest;
static Vec trashStep;
static f32 trashArc;
static TrashResult trashResult;
static u8 trashActive;
static s32 trashboxIndex;

/**
 * @note Address: stage04 .text 0x183C
 * @note Size: 0x5B8
 */
extern "C" void DrawTrashStack(void*)
{
	if (trashTarget == NULL) {
		return;
	}
	XObj* actor = trashObj;
	if (actor == NULL || !(actor->mStatus.mFlags & 1)) {
		return;
	}
	if (!trashActive) {
		return;
	}

	s32 count       = trashStackNum;
	const Vec pos   = actor->mMoveTranslate;
	const f32 angle = THIRD_PI + actor->mMoveRotate.y;
	HSD_JObj* jobj  = actor->mJObj;
	if (count < 0) {
		count = 0;
	}
	if (count > 10) {
		count = 10;
	}

	for (s32 i = 1; i < count; ++i) {
		const s32 column = (i - 1) % 4;
		Vec offset;
		if (column == 0) {
			offset.x = 0.0f;
			offset.y = 2.0f * (i - 1) / 4.0f + 2.0f;
			offset.z = 0.0f;
		} else {
			const f32 direction = DEG2RAD * (column * 120) + angle;
			offset.x            = 2.0f * (f32)sin(direction);
			offset.y            = 2.0f * (i - 1) / 4.0f + 1.0f;
			offset.z            = 2.0f * (f32)cos(direction);
		}
		HSD_JObjSetTranslateX(jobj, offset.x * trashStackScale + pos.x);
		HSD_JObjSetTranslateY(jobj, offset.y * trashStackScale + pos.y);
		HSD_JObjSetTranslateZ(jobj, offset.z * trashStackScale + pos.z);
		HSD_JObjDispAll(jobj, NULL, 7, 0);
	}
	HSD_JObjSetTranslateX(jobj, pos.x);
	HSD_JObjSetTranslateY(jobj, pos.y);
	HSD_JObjSetTranslateZ(jobj, pos.z);
}

/**
 * @note Address: stage04 .text 0x1DF4
 * @note Size: 0x7E0
 */
extern "C" void UpdateTrash(u32 frames)
{
	if (trashTarget != NULL && trashActive) {
		CPad pad(0);
		XObjChr* robot = lbl_8025C400.mPlayer;
		switch (trashState) {
		case TrashAwaitInput:
			trashObj = robot->mLift.mTarget; // the lifted object is the one to throw
			if (pad.mPad->mButton & PAD_BUTTON_A) {
				robot->SetAnim(9, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
				trashState++;
			} else if (pad.mPad->mTrigger & PAD_BUTTON_B) {
				trashResult = TrashCancelled;
				trashState  = TrashFinished;
			}
			break;
		case TrashAwaitTurn:
			// wait for the robot's turn
			if (robot->mMoveRotate.y == robot->mMoveRotate.mTarget.y) {
				robot->mLift.mState = 6;
				trashTarget->mStatus.mFlags |= 0x10000000000ULL;
				trashState++;
			}
			break;
		case TrashAwaitRelease:
			if (15.0f <= GetAnimFrame(robot->mJObj)) { // the toss anim's release frame
				robot->mLift.mTarget = NULL;
				trashObj->mStatus.mFlags &= ~0x400000000000000ULL; // no longer carried
				trashDest = trashTarget->mMoveTranslate;
				trashDest.y += 30.0f; // aim above the box
				trashPos    = trashObj->mMoveTranslate;
				trashStep.x = (trashDest.x - trashPos.x) / 36.0f; // 36 frames of flight
				trashArc    = 0.0f;
				trashStep.y = (trashDest.y - trashPos.y) / 36.0f;
				trashStep.z = (trashDest.z - trashPos.z) / 36.0f;
				trashState++;
			}
			break;
		case TrashInFlight: {
			Vec pos;
			if (30.0f <= GetAnimFrame(robot->mJObj) && GetAnimFrame(robot->mJObj) < 33.0f && !fn_8001E6C8(&lbl_8025C400.mSound, 0x1B9)) {
				fn_8001E904(&lbl_8025C400.mSound, 0x1B9, 0xFF);
			}
			trashArc += DEG2RAD * 5 * frames;
			if ((f32)sin(trashArc) < 0.0f) { // the arc is over (half a turn, 36 frames): release the piece
				trashResult = TrashScored;
				if (trashObj->mAttr._00 != NULL && trashObj->mAttr._00->GetCategory() == 8) {
					static_cast<XObjFlags*>(trashObj)->SetFlag();
				}
				trashObj->Release();
				trashObj   = NULL;
				trashState = TrashFinished;
			} else {
				pos.x = trashObj->mMoveTranslate.x;
				pos.y = trashObj->mMoveTranslate.y;
				pos.z = trashObj->mMoveTranslate.z;
				pos.y = trashTarget->mMoveTranslate.y;
				if (PSVECDistance(&trashTarget->mMoveTranslate, &pos) < 15.0f && trashObj->mMoveTranslate.y < 30.0f) {
					trashState = TrashBounce;
				} else {
					trashPos.x += trashStep.x * frames;
					trashPos.y += trashStep.y * frames;
					trashPos.z += trashStep.z * frames;
					pos = trashPos;
					pos.y += 10.0f * (f32)sin(trashArc); // the arc's height
					trashObj->SetMoveDir(&pos, 10.0f);
				}
			}
			break;
		}
		case TrashBounce: {
			trashResult = TrashMissed;
			// push it 2 units further out from the box, down to the ground
			Vec impactPos;
			impactPos.x     = trashObj->mMoveTranslate.x;
			impactPos.y     = trashObj->mMoveTranslate.y;
			impactPos.z     = trashObj->mMoveTranslate.z;
			const f32 angle = atan2(impactPos.x - trashTarget->mMoveTranslate.x, impactPos.z - trashTarget->mMoveTranslate.z);
			impactPos.x += 2.0f * (f32)sin(angle);
			impactPos.y = 0.0f;
			impactPos.z += 2.0f * (f32)cos(angle);
			trashObj->SetMoveDir(&impactPos, 1.0f);
			trashState = TrashFinished;
			break;
		}
		case TrashFinished:
			break;
		}
	}
}
// UpdateTrash

/**
 * @note Address: stage04 .text 0x25D4
 * @note Size: 0x48
 */
// CPad::~CPad

/**
 * @note Address: stage04 .text 0x261C
 * @note Size: 0xCC
 */
extern "C" void InitTrash(void*)
{
	XObj* actor;
	CGame* game = &lbl_8025C400;
	s32 count;
	s32 i;

	trashTarget   = NULL;
	trashObj      = NULL;
	trashboxIndex = -1;
	trashActive   = 0;
	count         = game->mObjectCount;
	for (i = 0; trashboxIndex < 0 && i < count; i++) {
		actor = game->mObjects[i];
		if (actor->mStatus.mFlags & 1) { // live objects only
			// the trashbox's object ids
			if (actor->mCoord._00->_00 == 0x12D) {
				trashboxIndex = i;
			}
			if (actor->mCoord._00->_00 == 0x477) {
				trashboxIndex = i;
			}
		}
	}
}

/**
 * @note Address: stage04 .text 0x26E8
 * @note Size: 0x100
 */
extern "C" s32 CmdIsNearTrashbox(s32 cmd, s32 count, s32* args)
{
	CGame* game;
	XObjChr* robot;
	XObj* box;

	if (trashboxIndex < 0) {
		return 0;
	}
	game  = &lbl_8025C400;
	robot = game->mPlayer;
	if (trashboxIndex != robot->mSupportIndices[0]) { // the box must be the contacted object
		return 0;
	}
	box = game->mObjects[trashboxIndex];
	CVec to;
	CVec from;
	from = robot->mMoveTranslate;
	to   = box->mMoveTranslate;
	to.y = from.y = 0.0f;
	if (11.5f < PSVECDistance(&from, &to)) {
		return 0;
	}
	return 1;
}

/**
 * @note Address: stage04 .text 0x27E8
 * @note Size: 0x9C
 */
extern "C" s32 CmdCancelTrash(s32 cmd, s32 count, s32* args)
{
	XObjChr* robot = lbl_8025C400.mPlayer;

	if (robot->mLift.mTarget != NULL) {
		robot->mLift.mState = 6;
	}
	if (trashObj != NULL && (trashObj->mStatus.mFlags & 1)) {
		trashObj->Release();
		trashObj = NULL;
	}
	return 0;
}

/**
 * @note Address: stage04 .text 0x2884
 * @note Size: 0x2C
 */
extern "C" s32 CmdEndTrash(s32 cmd, s32 count, s32* args)
{
	if (trashTarget != NULL) {
		trashObj    = NULL;
		trashActive = 0;
	}
	return 0;
}

/**
 * @note Address: stage04 .text 0x28B0
 * @note Size: 0x10
 */
extern "C" s32 CmdGetTrashResult(s32 cmd, s32 count, s32* args)
{
	return trashResult;
}

/**
 * @note Address: stage04 .text 0x28C0
 * @note Size: 0xA8
 */
extern "C" s32 CmdStartTrash(s32 cmd, s32 count, s32* args)
{
	CGame* game     = &lbl_8025C400;
	f32 scale       = args[2] / 100.0f; // percent
	s32 idx         = args[0];          // the trashbox's object index
	s32 num         = args[1];          // pieces in the stack
	trashTarget     = game->mObjects[idx];
	trashStackNum   = num;
	trashStackScale = scale;
	if (trashTarget != NULL) {
		trashResult = TrashPending;
		trashState  = TrashAwaitInput;
		trashActive = 1;
	}
	return 0;
}
