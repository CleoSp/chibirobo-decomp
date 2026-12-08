#include "game/wii/cgame.h"
#include "game/wii/cpadact.h"
#include "game/wii/xobjflags.h"
#include "game/wii/xobjchr.h"
#include "rel/wii/trash.h"

static XObj trashObjs[10];
static XObj* trashTarget;
static XObjFlags* trashObj;
static s32 trashStackNum;
static f32 trashStackScale;
static Vec trashPos;
static Vec trashDest;
static Vec trashStep;
static f32 trashArc;
static s32 trashState;
static s32 trashResult;
static s32 trashboxIndex;
static u8 trashActive;
static u8 trashObjsInitialized;

extern "C" s32 CmdStartTrash(s32 cmd, s32 count, s32* args)
{
	f32 scale       = args[2] / 100.0f;
	s32 idx         = args[0];
	s32 num         = args[1];
	trashTarget     = gGame.mXObjs.mObjects[idx];
	trashStackNum   = num;
	trashStackScale = scale;
	if (trashTarget != NULL) {
		trashResult = 0;
		trashState  = 0;
		trashActive = TRUE;
		if (gGame.GetPlayer()->mLift.mTarget != NULL) {
			InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 1, 1, 1);
		}
	}
	return 0;
}

extern "C" s32 CmdGetTrashResult(s32 cmd, s32 count, s32* args)
{
	return trashResult;
}

extern "C" s32 CmdEndTrash(s32 cmd, s32 count, s32* args)
{
	if (trashTarget != NULL) {
		trashObj    = NULL;
		trashActive = FALSE;
		InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 1);
	}
	return 0;
}

// NONMATCHING: the loop uses different registers.
extern "C" s32 CmdCancelTrash(s32 cmd, s32 count, s32* args)
{
	XObjChr* robot = gGame.GetPlayer();
	if (robot->mLift.mTarget != NULL) {
		robot->mLift.mState = 6;
	}
	if (trashObj != NULL && (trashObj->mStatus.mFlags & 1)) {
		trashObj->Release();
		trashObj = NULL;
	}
	for (s32 i = 0; i < 10; i++) {
		if ((trashObjs[i].mStatus.mFlags & 1) == 1) {
			trashObjs[i].Release();
		}
	}
	return 0;
}

extern "C" s32 fn_8016C398(s32 cmd, s32 count, s32* args)
{
	return CmdIsNearTrashbox(cmd, count, args);
}

extern "C" void InitTrash(void)
{
	XObj* actor;
	s32 count;

	trashTarget = NULL;
	trashObj    = NULL;
	if (!trashObjsInitialized) {
		for (s32 i = 0; i < 10; i++) {
			trashObjs[i].InitializeObject();
		}
		trashObjsInitialized = TRUE;
	}
	trashboxIndex = -1;
	trashActive   = 0;
	count         = gGame.mXObjs.mObjectCount;
	for (s32 i = 0; trashboxIndex < 0 && i < count; i++) {
		actor = gGame.mXObjs.mObjects[i];
		if (actor->mStatus.mFlags & 1) {
			// the trashbox's object ids
			if (actor->mCoord.mPlacement->mObjectId == 0x12D) {
				trashboxIndex = i;
			}
			if (actor->mCoord.mPlacement->mObjectId == 0x477) {
				trashboxIndex = i;
			}
		}
	}
}

// NONMATCHING: the state and local registers are scheduled differently.
extern "C" void UpdateTrash(u32 frames)
{
	if (trashTarget != NULL && trashActive) {
		XObjChr* robot = gGame.GetPlayer();
		switch (trashState) {
		case 0:
			trashObj = (XObjFlags*)robot->mLift.mTarget;
			if (trashObj != NULL) {
				for (s32 i = 0; i < 10; i++) {
					if ((trashObjs[i].mStatus.mFlags & 1) != 1) {
						trashObjs[i].LoadFromPlacement(trashObj->mCoord);
					}
				}
			}
			if (gWiiPointer.GetSwing(NULL, NULL)) {
				robot->SetAnim(9, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
				trashState++;
				InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 1);
			} else if (gWiiPointer.Check(2)) {
				trashResult = 4;
				trashState  = 99;
				InfoScrn_ApplyObjectGaugeCommand(&gGame.mInfoScrn, NULL, 0, 1, 1);
			}
			break;
		case 1:
			if (robot->mMoveRotate.y == robot->mMoveTarget1.y) {
				robot->mLift.mState = 6;
				trashTarget->mStatus.mFlags |= 0x10000000000ULL;
				trashState++;
			}
			break;
		case 2:
			if (14.0f <= robot->GetAnimFrame()) {
				robot->mLift.mTarget = NULL;
				trashObj->mStatus.mFlags &= ~0x400000000000000ULL;
				trashDest = *trashTarget->GetPos();
				trashDest.y += 30.0f;
				trashPos    = *trashObj->GetPos();
				trashStep.x = (trashDest.x - trashPos.x) / 36.0f;
				trashArc    = 0.0f;
				trashState++;
				trashStep.y = (trashDest.y - trashPos.y) / 36.0f;
				trashStep.z = (trashDest.z - trashPos.z) / 36.0f;
			}
			break;
		case 3: {
			if (30.0f <= robot->GetAnimFrame() && robot->GetAnimFrame() < 33.0f && !IsWiiSfxPlaying(&gGame.mSound, 0x226)) {
				PlayWiiSoundEffect(&gGame.mSound, 0x226, 1.0f, 0.0f);
			}
			trashArc += 0.08726646f * frames;
			if ((f32)sin(trashArc) < 0.0f) {
				trashResult = 2;
				if (trashObj->GetCategory() == 8) {
					trashObj->SetFlag();
				}
				trashObj->mStatus.mFlags &= ~0x10000ULL;
				trashState++;
			} else {
				CVec* objPos = trashObj->GetPos();
				Vec pos;
				pos.x = objPos->x;
				pos.y = objPos->y;
				pos.z = objPos->z;
				pos.y = trashTarget->GetPos()->y; // Wii retail reads the position through the GetPos virtual
				if (PSVECDistance(trashTarget->GetPos(), &pos) < 15.0f && trashObj->GetPos()->y < 30.0f) {
					trashState = 10;
				} else {
					trashPos.x += trashStep.x * frames;
					trashPos.y += trashStep.y * frames;
					trashPos.z += trashStep.z * frames;
					pos = trashPos;
					pos.y += 10.0f * (f32)sin(trashArc);
					trashObj->SetMoveDir(&pos, 10.0f);
				}
			}
			break;
		}
		case 4:
			trashObj->Release();
			trashObj = NULL;
			for (s32 i = 0; i < 10; i++) {
				if ((trashObjs[i].mStatus.mFlags & 1) == 1) {
					trashObjs[i].Release();
				}
			}
			trashState = 99;
			break;
		case 10: {
			trashResult  = 3;
			CVec* objPos = trashObj->GetPos();
			Vec impact;
			impact.x        = objPos->x;
			impact.y        = objPos->y;
			impact.z        = objPos->z;
			CVec* targetPos = trashTarget->GetPos();
			f32 angle       = atan2(impact.x - targetPos->x, impact.z - targetPos->z);
			impact.x += 2.0f * (f32)sin(angle);
			impact.y = 0.0f;
			impact.z += 2.0f * (f32)cos(angle);
			trashObj->SetMoveDir(&impact, 1.0f);
			trashState = 99;
			break;
		}
		case 99:
			break;
		}
	}
}

extern "C" void DrawTrashStack(void)
{
	if (trashTarget == NULL) {
		return;
	}
	if (trashObj == NULL || !(trashObj->mStatus.mFlags & 1)) {
		return;
	}
	if (!(trashObj->mStatus.mFlags & 0x10000)) {
		return;
	}
	if (!trashActive) {
		return;
	}

	s32 count = trashStackNum;
	Vec pos   = *trashObj->GetPos();
	f32 angle = 1.0471976f + trashObj->mMoveRotate.y;
	if (count < 0) {
		count = 0;
	}
	if (count > 10) {
		count = 10;
	}

	for (s32 i = 1; i < count; i++) {
		f32 x, y, z;
		if ((i - 1) % 4 == 0) { // every fourth piece sits on the axis
			x = 0.0f;
			z = x;
			y = 2.0f * (i - 1) / 4.0f + 2.0f;
		} else {
			x = 2.0f * (f32)sin(0.017453292f * ((i - 1) % 4 * 120) + angle); // the other three at 120 degrees
			y = 2.0f * (i - 1) / 4.0f + 1.0f;                                // half a unit higher each step
			z = 2.0f * (f32)cos(0.017453292f * ((i - 1) % 4 * 120) + angle);
		}

		XObj* obj = &trashObjs[i];
		if ((obj->mStatus.mFlags & 1) == 1) {
			Mtx mtx;
			PSMTXCopy(trashObj->GetWorldMtx(), mtx);
			mtx[0][3]        = x * trashStackScale + pos.x;
			mtx[1][3]        = y * trashStackScale + pos.y;
			mtx[2][3]        = z * trashStackScale + pos.z;
			obj->mBaseMtxPtr = obj->mBaseMtx;
			PSMTXCopy(mtx, obj->mBaseMtx);
			trashObjs[i].SetAnim(trashObj->GetAnimId(), TRUE, trashObj->GetAnimFrame(), 0.0f, 0.0f, 15.0f);
			gGame.mGs.mScene.GetRoot()->PushBack(obj->mObject.m_pScnMdl);
		}
	}

	gGame.mGs.mScene.GetRoot()->UpdateFrame();
	gGame.mGs.mScene.GetRoot()->CalcWorld();
	gGame.mGs.mScene.GetRoot()->CalcView();
	gGame.mGs.mScene.GetRoot()->GatherDrawScnObj();
	gGame.mGs.mScene.GetRoot()->DrawOpa();
	gGame.mGs.mScene.GetRoot()->DrawXlu();
	gGame.mGs.mScene.GetRoot()->Clear();
}

extern "C" void ExitTrash(void)
{
	for (s32 i = 0; i < 10; i++) {
		if ((trashObjs[i].mStatus.mFlags & 1) == 1) {
			trashObjs[i].Release();
		}
	}
}

extern "C" s32 CmdIsNearTrashbox(s32 cmd, s32 count, s32* args)
{
	if (trashboxIndex < 0) {
		return 0;
	}
	XObjChr* robot = gGame.GetPlayer();
	if (trashboxIndex != robot->mFloorContactObjects[0]) { // the box must be the contacted object
		return 0;
	}
	CVec from, to;
	CVec* pos = robot->GetPos();
	from.x    = pos->x;
	from.y    = pos->y;
	from.z    = pos->z;
	pos       = gGame.mXObjs.mObjects[trashboxIndex]->GetPos();
	to.x      = pos->x;
	to.y      = pos->y;
	to.z      = pos->z;
	from.y = to.y = 0.0f;
	if (11.5f < PSVECDistance(&from, &to)) {
		return 0;
	}
	return 1;
}
