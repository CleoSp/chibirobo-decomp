#include "game/wii/cgame.h"
#include "game/wii/xobjflags.h"
#include "rel/wii/ana.h"
#include "game/wii/xobjchr.h"

class Ana {
public:
	Ana() { }
	~Ana() { }
	virtual bool IsActive() { return mStatus.mFlags & 1; }

	void Set(f32 x, f32 y, f32 z)
	{
		mStatus.mFlags |= 1;
		mPos.x = x;
		mPos.y = y;
		mPos.z = z;
	}

	void SetJObj(s32 kind, s32 which)
	{
		mJObjKind  = kind;
		mJObjWhich = which;
	}

	Vec mPos;
	f32 mRotY;
	CStatus32 mStatus;
	s32 mId;
	s32 mJObjKind;
	s32 mJObjWhich;
};

class AnaNull : public Ana {
public:
	virtual bool IsActive() { return false; }
};

static Ana anas[20];
static AnaNull anaNull;
static XObj* flowerObjs[3];
static XObj anaXObjs[20][5];

s32 activeAnaNum;
static XObj* tutiAnaObj;
static XObj* tutiHutaObj;
static u8 anaXObjsInitialized;

inline Ana* GetAna(s32 id)
{
	if (id < 0 || id >= ARRAY_SIZE(anas)) {
		return &anaNull;
	}
	return &anas[id];
}

inline void ReleaseHeld(XObjChr* player)
{
	if (player->mLift.mTarget != NULL) {
		player->mLift.mTarget->mStatus.mFlags &= ~0x0400000000000000ULL;
		player->mLift.mTarget = NULL;
	}
	player->mLift.mState = 0;
}

inline void DropObj(XObj* obj)
{
	if (obj->GetCategory() == XOBJS::ITEMS) {
		static_cast<XObjItem*>(obj)->SetFlag();
	}
	obj->mReleaseCountdown = 2;
}

Ana* GetNearestAna(f32 x, f32 y, f32 z);

// NONMATCHING: retail forms the hole's address a second time for the position stores.
extern "C" s32 AddAna(s32 id, f32 x, f32 y, f32 z)
{
	CVec pos(x, y, z);

	if (id >= 0 && id < ARRAY_SIZE(anas)) {
		Ana& ana = anas[id];
		if (!(ana.mStatus.mFlags & 1)) {
			activeAnaNum++;
		}
		ana.Set(x, y, z);
		ana.mId = id;
		return id;
	}

	for (u32 i = 0; i < 20; i++) {
		if ((anas[i].mStatus.mFlags & 1) && PSVECDistance(&pos, &anas[i].mPos) < 5.0f) {
			return -1;
		}
	}
	for (u32 i = 0; i < 20; i++) {
		if (!(anas[i].mStatus.mFlags & 1)) {
			activeAnaNum++;
			anas[i].Set(x, y, z);
			anas[i].mId = i;
			return i;
		}
	}
	return -1;
}

s32 CmdAddAna(s32 cmd, s32 count, s32* args)
{
	if (count >= 4) {
		return AddAna(args[3], args[0] / 100.0f, args[1] / 100.0f, args[2] / 100.0f);
	}
	return AddAna(-1, args[0] / 100.0f, args[1] / 100.0f, args[2] / 100.0f);
}

// NONMATCHING: retail calls GetNearestAna out of line twice; this build inlines both calls.
s32 CmdFindNearestAna(s32 cmd, s32 count, s32* args)
{
	Ana* best = NULL;

	if (count == 3) {
		f32 x = args[0] / 100.0f;
		f32 y = args[1] / 100.0f;
		f32 z = args[2] / 100.0f;
		best  = GetNearestAna(x, y, z);
	} else {
		XObj* contact = gGame.mXObjs.mObjects[gGame.GetPlayer()->mFloorContactObjects[2]];
		if (contact != NULL) {
			best = GetNearestAna(contact->GetPos()->x, contact->GetPos()->y, contact->GetPos()->z);
		}
	}
	return best != NULL ? best->mId : -1;
}

Ana* GetNearestAna(f32 x, f32 y, f32 z)
{
	Ana* nearest = NULL;
	CVec pos(x, y, z);
	for (u32 i = 0; i < 20; i++) {
		if (anas[i].mStatus.mFlags & 1) {
			f32 dist = PSVECDistance(&pos, &anas[i].mPos);
			if (nearest == NULL || dist < PSVECDistance(&pos, &nearest->mPos)) {
				nearest = &anas[i];
			}
		}
	}
	return nearest;
}

s32 CmdSetTutiAna(s32 cmd, s32 count, s32* args)
{
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->SetJObj(1, 0);
	return 1;
}

s32 CmdPlantTane(s32 cmd, s32 count, s32* args)
{
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->SetJObj(2, 0);
	XObj* obj = gGame.GetPlayer()->mLift.mTarget;
	if (obj != NULL) {
		ReleaseHeld(gGame.GetPlayer());
		DropObj(obj);
	}
	return 1;
}

s32 CmdSetAnaJObj(s32 cmd, s32 count, s32* args)
{
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->SetJObj(args[1], args[2]);
	return 1;
}

s32 CmdSetAnaRotY(s32 cmd, s32 count, s32* args)
{
	Ana* ana   = GetAna(args[0]);
	ana->mRotY = 57.295776f * args[1];
	return 1;
}

s32 CmdDropHeldObj(s32 cmd, s32 count, s32* args)
{
	XObj* obj = gGame.GetPlayer()->mLift.mTarget;
	if (obj != NULL) {
		obj->mStatus.mFlags &= ~0x10000ULL;
		ReleaseHeld(gGame.GetPlayer());
		DropObj(obj);
	}
	return 0;
}

s32 CmdAttachAnaToRobo(s32 cmd, s32 count, s32* args)
{
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->mStatus.mFlags |= 8;
	return 0;
}

extern "C" void UpdateAnas(s32 dt)
{
}

// NONMATCHING: the reset and placement blocks are laid out differently.
extern "C" s32 InitAnas(void)
{
	s32 i;
	tutiAnaObj  = NULL;
	tutiHutaObj = NULL;
	for (i = 0; i < ARRAY_SIZE(flowerObjs); i++) {
		flowerObjs[i] = NULL;
	}
	activeAnaNum = 0;
	for (i = 0; i < ARRAY_SIZE(anas); i++) {
		anas[i].mStatus.mFlags = 0;
		anas[i].SetJObj(0, 0);
	}

	if (!anaXObjsInitialized) {
		anaXObjsInitialized = TRUE;
		for (s32 i = 0; i < 20; i++) {
			for (s32 j = 0; j < 5; j++) {
				anaXObjs[i][j].InitializeObject();
			}
		}
	}

	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; i++) {
		XObj* obj = gGame.mXObjs.mObjects[i];
		if (!(obj->mStatus.mFlags & 1)) {
			continue;
		}
		if (obj->mCoord.mPlacement->mObjectId == 0x2A9) {
			tutiAnaObj = obj;
			for (s32 j = 0; j < 20; j++) {
				if (!(anaXObjs[j][0].mStatus.mFlags & 1)) {
					anaXObjs[j][0].LoadFromPlacement(obj->mCoord);
				}
			}
		}
		if (obj->mCoord.mPlacement->mObjectId == 0x178) {
			tutiHutaObj = obj;
			for (s32 j = 0; j < 20; j++) {
				if (!(anaXObjs[j][1].mStatus.mFlags & 1)) {
					anaXObjs[j][1].LoadFromPlacement(obj->mCoord);
				}
			}
		}
		if (obj->mCoord.mPlacement->mObjectId == 0x2B7) {
			flowerObjs[0] = obj;
			for (s32 j = 0; j < 20; j++) {
				if (!(anaXObjs[j][2].mStatus.mFlags & 1)) {
					anaXObjs[j][2].LoadFromPlacement(obj->mCoord);
				}
			}
		}
		if (obj->mCoord.mPlacement->mObjectId == 0x2B8) {
			flowerObjs[1] = obj;
			for (s32 j = 0; j < 20; j++) {
				if (!(anaXObjs[j][3].mStatus.mFlags & 1)) {
					anaXObjs[j][3].LoadFromPlacement(obj->mCoord);
				}
			}
		}
		if (obj->mCoord.mPlacement->mObjectId == 0x2B9) {
			flowerObjs[2] = obj;
			for (s32 j = 0; j < 20; j++) {
				if (!(anaXObjs[j][4].mStatus.mFlags & 1)) {
					anaXObjs[j][4].LoadFromPlacement(obj->mCoord);
				}
			}
		}
	}
	return 1;
}

extern "C" void ExitAnas(void)
{
	for (s32 i = 0; i < 20; i++) {
		for (s32 j = 0; j < 5; j++) {
			anaXObjs[i][j].Release();
		}
	}
}

extern "C" XObj* GetAnaJObj(s32 index, s32 kind, s32 which)
{
	XObj* result = NULL;
	if (tutiAnaObj == NULL) {
		return NULL;
	}
	if (which < 0 || which >= ARRAY_SIZE(flowerObjs)) {
		which = 0;
	}

	XObj* obj = &anaXObjs[index][which + 2];
	switch (kind) {
	case 1:
		result = &anaXObjs[index][0];
		break;
	case 2:
		result = &anaXObjs[index][1];
		break;
	case 3:
		if (obj != NULL) {
			result = &anaXObjs[index][2];
			result->SetAnim(1, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		break;
	case 4:
		if (obj != NULL) {
			result = obj;
			result->SetAnim(2, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		break;
	case 5:
		if (obj != NULL) {
			result = obj;
			result->SetAnim(3, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		break;
	case 6:
		if (obj != NULL) {
			result = obj;
			result->SetAnim(4, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		break;
	case 7:
		if (obj != NULL) {
			result = obj;
			result->SetAnim(5, TRUE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
		break;
	}
	return result;
}

// NONMATCHING: the position and scene-list registers differ.
extern "C" void DrawAnas(void)
{
	for (u32 i = 0; i < 20; i++) {
		if (!(anas[i].mStatus.mFlags & 1)) {
			continue;
		}
		XObj* obj = GetAnaJObj(i, anas[i].mJObjKind, anas[i].mJObjWhich);
		if (obj == NULL) {
			continue;
		}
		Vec pos;
		if (anas[i].mStatus.mFlags & 8) {
			pos = fn_800E5A2C(gGame.GetPlayer());
		} else {
			pos = anas[i].mPos;
		}
		obj->SetPos(pos);
		gGame.mGs.mScene.GetRoot()->PushBack(obj->mObject.m_pScnMdl);
	}

	gGame.mGs.mScene.GetRoot()->UpdateFrame();
	gGame.mGs.mScene.GetRoot()->CalcWorld();
	gGame.mGs.mScene.GetRoot()->CalcView();
	gGame.mGs.mScene.GetRoot()->GatherDrawScnObj();
	gGame.mGs.mScene.GetRoot()->DrawOpa();
	gGame.mGs.mScene.GetRoot()->DrawXlu();
	gGame.mGs.mScene.GetRoot()->Clear();
}
