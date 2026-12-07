#include "Version.h"
#include "game/hsd_jobj.h"
#include "game/ut.h"
#include "game/cgame.h"

extern "C" {
void OSReport(const char* msg, ...);
f32 PSVECDistance(const Vec* a, const Vec* b);
}

struct UnkIdData {
	s32 mId; // _00
};

struct UnkKindData {
	u8 _00[0x14]; // _00
	s16 mKind;    // _14
};

// game object class from the dol
class XObj {
public:
	HSD_JObj* mJObj; // _00
	u8 _04[0x30];    // _04
	// _34 vtable
	virtual void vf08();  // _08
	virtual void vf0C();  // _0C
	virtual void vf10();  // _10
	virtual void vf14();  // _14
	virtual void vf18();  // _18
	virtual void vf1C();  // _1C
	virtual void vf20();  // _20
	virtual void vf24();  // _24
	virtual void vf28();  // _28
	virtual void vf2C();  // _2C
	virtual void vf30();  // _30
	virtual void vf34();  // _34
	virtual void vf38();  // _38
	virtual void vf3C();  // _3C
	virtual void vf40();  // _40
	virtual void vf44();  // _44
	virtual void vf48();  // _48
	virtual void vf4C();  // _4C
	virtual void vf50();  // _50
	virtual void vf54();  // _54
	virtual void vf58();  // _58
	virtual void vf5C();  // _5C
	virtual void vf60();  // _60
	virtual void vf64();  // _64
	virtual void vf68();  // _68
	virtual void vf6C();  // _6C
	virtual void vf70();  // _70
	virtual void vf74();  // _74
	virtual void vf78();  // _78
	virtual void vf7C();  // _7C
	virtual void vf80();  // _80
	virtual void vf84();  // _84
	virtual void vf88();  // _88
	virtual void vf8C();  // _8C
	virtual void vf90();  // _90
	virtual void vf94();  // _94
	virtual void vf98();  // _98
	virtual void vf9C();  // _9C
	virtual void vfA0();  // _A0
	virtual void vfA4();  // _A4
	virtual void vfA8();  // _A8
	virtual void vfAC();  // _AC
	virtual void vfB0();  // _B0
	virtual void vfB4();  // _B4
	virtual void vfB8();  // _B8
	virtual void vfBC();  // _BC
	virtual void vfC0();  // _C0
	virtual void vfC4();  // _C4
	virtual void vfC8();  // _C8
	virtual void vfCC();  // _CC
	virtual void vfD0();  // _D0
	virtual void vfD4();  // _D4
	virtual void vfD8();  // _D8
	virtual void vfDC();  // _DC
	virtual void vfE0();  // _E0
	virtual void vfE4();  // _E4
	virtual void vfE8();  // _E8
	virtual void vfEC();  // _EC
	virtual void vfF0();  // _F0
	virtual void vfF4();  // _F4
	virtual void vfF8();  // _F8
	virtual void vfFC();  // _FC
	virtual void vf100(); // _100
	virtual void vf104(); // _104
	virtual void vf108(); // _108
	virtual void vf10C(); // _10C
	virtual void vf110(); // _110
	virtual void vf114(); // _114
	virtual void vf118(); // _118
	virtual void vf11C(); // _11C
	virtual void vf120(); // _120
	virtual void vf124(); // _124
	virtual void vf128(); // _128
	virtual void vf12C(); // _12C
	virtual void vf130(); // _130
	virtual void vf134(); // _134
	virtual void vf138(); // _138
	virtual void vf13C(); // _13C
	virtual void vf140(); // _140
	virtual void vf144(); // _144
	virtual u32 vf148();  // _148

#if defined(VERSION_JP)
	u8 _38[0xC0 - 0x38]; // _38
#else
	u8 _38[0xC8 - 0x38]; // _38
#endif
	Vec mPos;             // _C8 (JP: _C0)
	u8 _D4[0x228 - 0xD4]; // _D4 (JP: _CC)
	u64 mFlags;           // _228 (JP: _220)
	u8 _230[0x8];         // _230 (JP: _228)
	UnkIdData* mIdData;   // _238 (JP: _230)
#if defined(VERSION_JP)
	u8 _234[0x4]; // _234
#else
	u8 _23C[0x4]; // _23C
#endif
	UnkKindData* mKind; // _240 (JP: _238)
#if defined(VERSION_JP)
	u8 _23C[0x970 - 0x23C]; // _23C
#else
	u8 _244[0x980 - 0x244]; // _244
#endif
	u32* mBits; // _980 (JP: _970)
};

struct RoboView {
#if defined(VERSION_JP)
	u8 _000[0x9CC]; // _000
#else
	u8 _000[0x9DC]; // _000
#endif
	s32 mPlayerIdx; // _9DC (JP: _9CC)
	u8 _9E0[0x68];  // _9E0 (JP: _9D0)
	s32 _A48;       // _A48 (JP: _A38)
	u8 _A4C[0x18];  // _A4C (JP: _A3C)
	XObj* mHeld;    // _A64 (JP: _A54)
};

// sizes of the views, not the real objects
#if defined(VERSION_JP)
typedef char AnaXObjViewSizeCheck[sizeof(XObj) == 0x978 ? 1 : -1];
typedef char AnaRoboViewSizeCheck[sizeof(RoboView) == 0xA58 ? 1 : -1];
#else
typedef char AnaXObjViewSizeCheck[sizeof(XObj) == 0x988 ? 1 : -1];
typedef char AnaRoboViewSizeCheck[sizeof(RoboView) == 0xA68 ? 1 : -1];
#endif

extern "C" CVec GetPlayerCarryJointWorldPosition(RoboView* mgr);

class Ana {
public:
	Ana() { }
	~Ana() { }
	virtual bool IsActive();

	void SetJObj(s32 kind, s32 which)
	{
		mJObjKind  = kind;
		mJObjWhich = which;
	}

	Vec mPos;        // _04
	f32 mRotY;       // _10
	CStatus mStatus; // _14
	s32 mId;         // _1C
	s32 mJObjKind;   // _20
	s32 mJObjWhich;  // _24
};

class AnaNull : public Ana {
public:
	virtual bool IsActive() { return false; }
};

#define ANA_NUM        20
#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

s32 activeAnaNum;
static Ana anas[ANA_NUM];
static AnaNull anaNull;
XObj* tutiAnaObj;
XObj* tutiHutaObj;
XObj* flowerObjs[3];

inline Ana* GetAna(s32 id)
{
	if (id < 0 || id >= ARRAY_COUNT(anas)) {
		return &anaNull;
	}
	return &anas[id];
}

inline Ana* GetNearestAna(f32 x, f32 y, f32 z)
{
	Ana* nearest = NULL;
	u32 i;
	CVec pos(x, y, z);
#if !defined(VERSION_GGTP01)
	OSReport("%4.2f %4.2f %4.2f\n", x, y, z);
#endif
	for (i = 0; i < ARRAY_COUNT(anas); i++) {
		if (anas[i].mStatus.mFlags & 1) {
			f32 dist = PSVECDistance(&pos, &anas[i].mPos);
			if (nearest == NULL || dist < PSVECDistance(&pos, &nearest->mPos)) {
				nearest = &anas[i];
			}
		}
	}
	return nearest;
}

inline void ReleaseHeld(RoboView* mgr)
{
	XObj* held = mgr->mHeld;
	if (held != NULL) {
		held->mFlags &= ~0x0400000000000000ULL;
		mgr->mHeld = NULL;
	}
	mgr->_A48 = 0;
}

// caller checks too, retail tests the pointer twice
inline s32 GetKindData(UnkKindData* data)
{
	return data != NULL ? data->mKind : 0;
}

inline s16 GetKind(XObj* obj)
{
	return obj->mKind != NULL ? GetKindData(obj->mKind) : -1;
}

inline void DropObj(XObj* obj)
{
	if (GetKind(obj) == 8) {
		u32 bit = obj->vf148();
		obj->mBits[bit >> 5] |= 1 << (bit & 31);
	}
	obj->vf54();
}

extern "C" HSD_JObj* GetAnaJObj(s32 kind, s32 which);

/**
 * @note Address: stage04 .text 0x2A8
 * @note Size: 0x48
 */
// CVec::~CVec

/**
 * @note Address: stage04 .text 0x2F0
 * @note Size: 0x2FC
 */
extern "C" void Ana_Draw(Ana* ana)
{
	HSD_JObj* jobj = GetAnaJObj(ana->mJObjKind, ana->mJObjWhich);
	f32 x, y, z;

	if (jobj == NULL) {
		return;
	}
	if (ana->mStatus.mFlags & 8) {
		const CVec& pos = GetPlayerCarryJointWorldPosition((RoboView*)lbl_8025C400.mPlayer);
		x               = pos.x;
		y               = pos.y;
		z               = pos.z;
	} else {
		x = ana->mPos.x;
		y = ana->mPos.y;
		z = ana->mPos.z;
	}
	HSD_JObjSetTranslateX(jobj, x);
	HSD_JObjSetTranslateY(jobj, y);
	HSD_JObjSetTranslateZ(jobj, z);
	HSD_JObjSetRotationY(jobj, ana->mRotY);
	HSD_JObjDispAll(jobj, NULL, 7, 0);
}

/**
 * @note Address: stage04 .text 0x5EC
 * @note Size: 0x460
 */
extern "C" HSD_JObj* GetAnaJObj(s32 kind, s32 which)
{
	HSD_JObj* jobj0;
	HSD_JObj* jobj1;
	XObj* obj;

	if (tutiAnaObj == NULL) {
		return NULL;
	}
	jobj0 = tutiAnaObj->mJObj;
	jobj1 = NULL;
	if (tutiHutaObj != NULL) {
		jobj1 = tutiHutaObj->mJObj;
	}
	if (which < 0 || which >= ARRAY_COUNT(flowerObjs)) {
		which = 0;
	}
	obj = flowerObjs[which];
	switch (kind) {
	case 1:
		return jobj0;
	case 2:
		return jobj1;
	case 3: {
		if (obj == NULL) {
			return NULL;
		}
		s32 path[2] = { 0, 0 };
		return GetJointByPath(obj->mJObj, path, 1);
	}
	case 4: {
		if (obj == NULL) {
			return NULL;
		}
		s32 path[2] = { 1, 0 };
		return GetJointByPath(obj->mJObj, path, 1);
	}
	case 5: {
		if (obj == NULL) {
			return NULL;
		}
		s32 path[2] = { 2, 0 };
		return GetJointByPath(obj->mJObj, path, 1);
	}
	case 6:
		if (obj == NULL) {
			return NULL;
		}
		if (which == 0) {
			s32 path[2] = { 4, 0 };
			return GetJointByPath(obj->mJObj, path, 1);
		} else {
			s32 path[2] = { 3, 0 };
			return GetJointByPath(obj->mJObj, path, 1);
		}
	case 7:
		if (obj == NULL) {
			return NULL;
		}
		if (which == 0) {
			s32 path[2] = { 3, 0 };
			return GetJointByPath(obj->mJObj, path, 1);
		} else {
			s32 path[2] = { 4, 0 };
			return GetJointByPath(obj->mJObj, path, 1);
		}
	}
	return NULL;
}

/**
 * @note Address: stage04 .text 0xA4C
 * @note Size: 0x250
 */
extern "C" s32 AddAna(s32 id, f32 x, f32 y, f32 z)
{
	CVec pos(x, y, z);
	u32 i;

	if (id >= 0 && id < ARRAY_COUNT(anas)) {
		if (!(anas[id].mStatus.mFlags & 1)) {
			activeAnaNum++;
		}
#if !defined(VERSION_GGTP01)
		OSReport("id=%d,%4.2f,%4.2f,%4.2f\n", id, x, y, z);
		OSReport("Ana::%4.2f, %4.2f, %4.2f\n", x, y, z);
#endif
		anas[id].mStatus.mFlags |= 1;
		anas[id].mPos.x = x;
		anas[id].mPos.y = y;
		anas[id].mPos.z = z;
		anas[id].mId    = id;
		return id;
	}

	for (i = 0; i < ARRAY_COUNT(anas); i++) {
		if ((anas[i].mStatus.mFlags & 1) && PSVECDistance(&pos, &anas[i].mPos) < 5.0f) {
			return -1;
		}
	}
	for (i = 0; i < ARRAY_COUNT(anas); i++) {
		if (!(anas[i].mStatus.mFlags & 1)) {
			activeAnaNum++;
#if !defined(VERSION_GGTP01)
			OSReport("Ana::%4.2f, %4.2f, %4.2f\n", x, y, z);
#endif
			anas[i].mStatus.mFlags |= 1;
			anas[i].mPos.x = x;
			anas[i].mPos.y = y;
			anas[i].mPos.z = z;
			anas[i].mId    = i;
			return i;
		}
	}
	return -1;
}

// AddAna

/**
 * @note Address: stage04 .text 0xC9C
 * @note Size: 0x5C
 */
extern "C" void DrawAnas(void)
{
	u32 i;
	for (i = 0; i < ANA_NUM; i++) {
		if (anas[i].mStatus.mFlags & 1) {
			Ana_Draw(&anas[i]);
		}
	}
}

/**
 * @note Address: stage04 .text 0xCF8
 * @note Size: 0x4
 */
extern "C" void UpdateAnas(void)
{
}

/**
 * @note Address: stage04 .text 0xCFC
 * @note Size: 0x14C
 */
extern "C" void InitAnas(void)
{
	s32 num;
	s32 i;
	u32 j;

	for (j = 0; j < ANA_NUM; j++) {
		anas[j].mStatus.mFlags = 0;
	}
	for (j = 0; j < ARRAY_COUNT(flowerObjs); j++) {
		flowerObjs[j] = NULL;
	}
	num          = lbl_8025C400.mObjectCount;
	tutiAnaObj   = NULL;
	tutiHutaObj  = NULL;
	activeAnaNum = 0;

	for (i = 0; i < num; i++) {
		XObj* obj = lbl_8025C400.mObjects[i];
		if (obj->mFlags & 1) {
			if (obj->mIdData->mId == 0x2A9) {
				tutiAnaObj = obj;
			}
			if (obj->mIdData->mId == 0x178) {
				tutiHutaObj = obj;
			}
			if (obj->mIdData->mId == 0x2B7) {
				flowerObjs[0] = obj;
			}
			if (obj->mIdData->mId == 0x2B8) {
				flowerObjs[1] = obj;
			}
			if (obj->mIdData->mId == 0x2B9) {
				flowerObjs[2] = obj;
			}
		}
	}
}

// InitAnas

/**
 * @note Address: stage04 .text 0xE48
 * @note Size: 0x88
 */
extern "C" s32 CmdAttachAnaToRobo(s32 cmd, s32 argc, s32* args)
{
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->mStatus.mFlags |= 8;
	return 0;
}

/**
 * @note Address: stage04 .text 0xED0
 * @note Size: 0xC
 */
bool Ana::IsActive()
{
	return mStatus.mFlags & 1;
}

/**
 * @note Address: stage04 .text 0xEDC
 * @note Size: 0x118
 */
extern "C" s32 CmdDropHeldObj(s32 cmd, s32 argc, s32* args)
{
	XObj* obj = ((RoboView*)lbl_8025C400.mPlayer)->mHeld;
	if (obj != NULL) {
		obj->mFlags &= ~0x10000ULL;
		ReleaseHeld((RoboView*)lbl_8025C400.mPlayer);
		DropObj(obj);
	}
	return 0;
}

// CmdDropHeldObj

/**
 * @note Address: stage04 .text 0xFF4
 * @note Size: 0x74
 */
extern "C" s32 CmdSetAnaRotY(s32 cmd, s32 argc, s32* args)
{
	Ana* ana   = GetAna(args[0]);
	ana->mRotY = 57.295776f * args[1];
	return 1;
}

/**
 * @note Address: stage04 .text 0x1068
 * @note Size: 0x98
 */
extern "C" s32 CmdSetAnaJObj(s32 cmd, s32 argc, s32* args)
{
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->SetJObj(args[1], args[2]);
	return 1;
}

/**
 * @note Address: stage04 .text 0x1100
 * @note Size: 0x14C
 */
extern "C" s32 CmdPlantTane(s32 cmd, s32 argc, s32* args)
{
	XObj* obj;
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->SetJObj(2, 0);
	obj = ((RoboView*)lbl_8025C400.mPlayer)->mHeld;
	if (obj != NULL) {
		ReleaseHeld((RoboView*)lbl_8025C400.mPlayer);
		DropObj(obj);
	}
	return 1;
}

/**
 * @note Address: stage04 .text 0x124C
 * @note Size: 0x240
 */
extern "C" s32 CmdFindNearestAna(s32 cmd, s32 argc, s32* args)
{
	Ana* best = NULL;

	if (argc == 3) {
		f32 x = args[0] / 100.0f;
		f32 y = args[1] / 100.0f;
		f32 z = args[2] / 100.0f;
		best  = GetNearestAna(x, y, z);
	} else {
		XObj* player = lbl_8025C400.mObjects[((RoboView*)lbl_8025C400.mPlayer)->mPlayerIdx];
		if (player != NULL) {
			best = GetNearestAna(player->mPos.x, player->mPos.y, player->mPos.z);
			// retail tests the player's result here and again below
			if (best != NULL) {
				return best->mId;
			}
		}
	}
	if (best != NULL) {
		return best->mId;
	}
	return -1;
}

/**
 * @note Address: stage04 .text 0x148C
 * @note Size: 0x8C
 */
extern "C" s32 CmdSetTutiAna(s32 cmd, s32 argc, s32* args)
{
	Ana* ana = GetAna(args[0]);
	if (!ana->IsActive()) {
		return 0;
	}
	ana->SetJObj(1, 0);
	return 1;
}

/**
 * @note Address: stage04 .text 0x1518
 * @note Size: 0x10C
 */
extern "C" s32 CmdAddAna(s32 cmd, s32 argc, s32* args)
{
	if (argc >= 4) {
		return AddAna(args[3], args[0] / 100.0f, args[1] / 100.0f, args[2] / 100.0f);
	}
	return AddAna(-1, args[0] / 100.0f, args[1] / 100.0f, args[2] / 100.0f);
}

/**
 * @note Address: stage04 .text 0x1624
 * @note Size: 0x9C
 */
// static initializer for anas and anaNull

/**
 * @note Address: stage04 .text 0x16C0
 * @note Size: 0x8
 */
// AnaNull::IsActive, inline in the class above

/**
 * @note Address: stage04 .text 0x16C8
 * @note Size: 0x70
 */
// AnaNull::~AnaNull, compiler made

/**
 * @note Address: stage04 .text 0x1738
 * @note Size: 0x48
 */
// CStatus::~CStatus, inline in the class above

/**
 * @note Address: stage04 .text 0x1780
 * @note Size: 0x38
 */
// destroys anas at exit, compiler made

/**
 * @note Address: stage04 .text 0x17B8
 * @note Size: 0x60
 */
// Ana::~Ana

/**
 * @note Address: stage04 .text 0x1818
 * @note Size: 0x24
 */
// Ana::Ana
