#include "Version.h"
#include "game/hsd_jobj.h"
#include "game/ut.h"
#include "game/cgame.h"
#include "game/gmath.h"

extern "C" double sin(double x);
extern "C" double cos(double x);
extern "C" double atan2(double y, double x);
extern "C" f32 PSVECDistance(Vec* a, Vec* b);

extern "C" s32 fn_8001E6C8(void* obj, s32 id);
extern "C" void fn_8001E904(void* obj, s32 id, s32 arg);

// todo: copied inline, clean up
inline f32 HSD_AObjGetCurrentFrame(HSD_AObj* aobj)
{
	((aobj) ? ((void)0) : __assert("aobj.h", 149, "aobj"));
	return aobj->curr_frame;
}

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

struct XObj;

struct UnkKindData {
	u8 _00[0x14]; // _00
	s16 _14;      // _14
};

struct XObj {
	HSD_JObj* jobj; // _00
	u8 _04[0x30];   // _04
	// _34 vtable
	virtual void vf08(); // _08
	virtual void vf0C(); // _0C
	virtual void vf10(); // _10
	virtual void vf14(); // _14
	virtual void vf18(); // _18
	virtual void vf1C(); // _1C
	virtual void vf20(); // _20
	virtual void vf24(); // _24
	virtual void vf28(); // _28
	virtual void vf2C(); // _2C
	virtual void vf30(); // _30
	virtual void vf34(); // _34
	virtual void vf38(); // _38
	virtual void vf3C(); // _3C
	virtual void vf40(); // _40
	virtual void vf44(); // _44
	virtual void vf48(); // _48
	virtual void vf4C(); // _4C
	virtual void vf50(); // _50
	virtual void vf54(); // _54
	virtual void vf58(); // _58
	virtual void vf5C(); // _5C
	virtual void vf60(); // _60
	virtual void vf64(); // _64
	virtual void vf68(); // _68
	virtual void vf6C(); // _6C
	virtual void vf70(); // _70
	virtual void vf74(); // _74

	virtual void vf78(Vec* pos, f32 arg); // _78

	virtual void vf7C(); // _7C

	virtual void vf80(s32 arg, s32 arg2, s32 arg3, s32 arg4, s32 arg5, f32 arg6, f32 arg7, f32 arg8, f32 arg9); // _80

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
	Vec _C8;           // _C8 in Japan _C0
	u8 _D4[0x28];      // _D4 in Japan _CC
	f32 _FC;           // _FC in Japan _F4
	u8 _100[0xC];      // _100 in Japan _F8
	f32 _10C;          // _10C in Japan _104
	u8 _110[0x118];    // _110 in Japan _108
	u64 _228;          // _228 in Japan _220
	u8 _230[0x8];      // _230 in Japan _228
	s32* _238;         // _238 in Japan _230
	u8 _23C[0x4];      // _23C in Japan _234
	UnkKindData* _240; // _240 in Japan _238
#if defined(VERSION_JP)
	u8 _244[0x970 - 0x23C]; // _244 in Japan _23C
#else
	u8 _244[0x980 - 0x244]; // _244
#endif
	u32* _980;     // _980 in Japan _970
	u8 _984[0x50]; // _984 in Japan _974
	s32 _9D4;      // _9D4 in Japan _9C4
	u8 _9D8[0x70]; // _9D8 in Japan _9C8
	s32 _A48;      // _A48 in Japan _A38
	u8 _A4C[0x18]; // _A4C in Japan _A3C
	XObj* _A64;    // _A64 in Japan _A54
};

#if defined(VERSION_JP)
typedef char TrashXObjViewSizeCheck[sizeof(XObj) == 0xA58 ? 1 : -1];
#else
typedef char TrashXObjViewSizeCheck[sizeof(XObj) == 0xA68 ? 1 : -1];
#endif

static XObj* trashTarget;
static s32 trashStackNum;
static f32 trashStackScale;
static XObj* trashObj;
static s32 trashState;
static Vec trashPos;
static Vec trashDest;
static Vec trashStep;
static f32 trashArc;
static s32 trashResult;
static u8 trashActive;
static s32 trashboxIndex;

extern "C" void DrawTrashStack(void* arg);
extern "C" void UpdateTrash(u32 frames);
extern "C" void InitTrash(void* arg);
extern "C" s32 CmdIsNearTrashbox(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdCancelTrash(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdEndTrash(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdGetTrashResult(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdStartTrash(s32 cmd, s32 arg, s32* arg2);

/**
 * @note Address: stage04 .text 0x183C
 * @note Size: 0x5B8
 */
extern "C" void DrawTrashStack(void* arg)
{
	XObj* actor;
	HSD_JObj* jobj;
	Vec pos;
	f32 angle;
	f32 x;
	f32 y;
	f32 z;
	s32 count;
	s32 i;

	if (trashTarget == NULL) {
		return;
	}
	actor = trashObj;
	if (actor == NULL || !(actor->_228 & 1)) {
		return;
	}
	if (!trashActive) {
		return;
	}

	count = trashStackNum;
	pos   = actor->_C8;
	angle = 1.0471976f + actor->_FC;
	jobj  = actor->jobj;
	if (count < 0) {
		count = 0;
	}
	if (count > 10) {
		count = 10;
	}

	for (i = 1; i < count; i++) {
		int step = i - 1;
		if (step % 4 == 0) {
			x = 0.0f;
			z = x;
			y = 2.0f * step * 0.25f + 2.0f;
		} else {
			f32 a = DEG2RAD * (step % 4 * 120) + angle;
			x     = 2.0f * (f32)sin(a);
			y     = 2.0f * (i - 1) * 0.25f + 1.0f;
			z     = 2.0f * (f32)cos(a);
		}
		HSD_JObjSetTranslateX(jobj, x * trashStackScale + pos.x);
		HSD_JObjSetTranslateY(jobj, y * trashStackScale + pos.y);
		HSD_JObjSetTranslateZ(jobj, z * trashStackScale + pos.z);
		HSD_JObjDispAll(jobj, NULL, 7, 0);
	}
	HSD_JObjSetTranslateX(jobj, pos.x);
	HSD_JObjSetTranslateY(jobj, pos.y);
	HSD_JObjSetTranslateZ(jobj, pos.z);
}
// DrawTrashStack

/**
 * @note Address: stage04 .text 0x1DF4
 * @note Size: 0x7E0
 */
extern "C" void UpdateTrash(u32 frames)
{
	XObj* robot;

	if (trashTarget == NULL || !trashActive) {
		return;
	}

	CPad pad(0);
	robot = (XObj*)lbl_8025C400.mPlayer;
	switch (trashState) {
	case 0:
		trashObj = robot->_A64;
		if (pad.mPad->mButton & 0x100) {
			robot->vf80(9, 0, 0, 0, 0, 0.0f, 1.0f, 0.0f, 10.0f);
			trashState++;
		} else if (pad.mPad->mTrigger & 0x200) {
			trashState  = 99;
			trashResult = 4;
		}
		break;
	case 1:
		if (robot->_FC == robot->_10C) {
			robot->_A48 = 6;
			trashTarget->_228 |= 0x10000000000ULL;
			trashState++;
		}
		break;
	case 2:
		if (GetAnimFrame(robot->jobj) >= 15.0f) {
			robot->_A64 = NULL;
			trashObj->_228 &= ~0x400000000000000ULL;
			trashDest.x = trashTarget->_C8.x;
			trashDest.y = trashTarget->_C8.y;
			trashDest.z = trashTarget->_C8.z;
			trashDest.y = trashTarget->_C8.y + 30.0f;
			trashPos.x  = trashObj->_C8.x;
			trashPos.y  = trashObj->_C8.y;
			trashPos.z  = trashObj->_C8.z;
			trashArc    = 0.0f;
			trashState++;
			trashStep.x = (trashDest.x - trashPos.x) / 36.0f;
			trashStep.y = (trashDest.y - trashPos.y) / 36.0f;
			trashStep.z = (trashDest.z - trashPos.z) / 36.0f;
		}
		break;
	case 3: {
		if (GetAnimFrame(robot->jobj) >= 30.0f && GetAnimFrame(robot->jobj) < 33.0f) {
			void* obj = &lbl_8025C400.mSound;
			if (!fn_8001E6C8(obj, 0x1B9)) {
				fn_8001E904(obj, 0x1B9, 0xFF);
			}
		}
		trashArc += 0.08726646f * frames;
		if ((f32)sin(trashArc) < 0.0f) {
			XObj* held  = trashObj;
			trashResult = 2;
			if ((held->_240 != NULL ? (held->_240 != NULL ? held->_240->_14 : 0) : -1) == 8) {
				u32 bit = held->vf148();
				held->_980[bit >> 5] |= 1 << (bit & 31);
			}
			trashObj->vf54();
			trashObj   = NULL;
			trashState = 99;
		} else {
			Vec pos;
			pos.x = trashObj->_C8.x;
			pos.y = trashObj->_C8.y;
			pos.z = trashObj->_C8.z;
			pos.y = trashTarget->_C8.y;
			if (PSVECDistance(&trashTarget->_C8, &pos) < 15.0f && trashObj->_C8.y < 30.0f) {
				trashState = 10;
			} else {
				trashPos.x += trashStep.x * frames;
				trashPos.y += trashStep.y * frames;
				trashPos.z += trashStep.z * frames;
				pos.x = trashPos.x;
				pos.y = trashPos.y;
				pos.z = trashPos.z;
				pos.y += 10.0f * (f32)sin(trashArc);
				trashObj->vf78(&pos, 10.0f);
			}
		}
		break;
	}
	case 10: {
		Vec pos;
		f32 angle;
		trashResult = 3;
		pos.x       = trashObj->_C8.x;
		pos.y       = trashObj->_C8.y;
		pos.z       = trashObj->_C8.z;
		angle       = atan2(pos.x - trashTarget->_C8.x, pos.z - trashTarget->_C8.z);
		pos.x += 2.0f * (f32)sin(angle);
		pos.y = 0.0f;
		pos.z += 2.0f * (f32)cos(angle);
		trashObj->vf78(&pos, 1.0f);
		trashState = 99;
		break;
	}
	case 99:
		break;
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
extern "C" void InitTrash(void* arg)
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
		if (actor->_228 & 1) {
			if (*actor->_238 == 0x12D) {
				trashboxIndex = i;
			}
			if (*actor->_238 == 0x477) {
				trashboxIndex = i;
			}
		}
	}
}

// needed as an inline for the stack layout of the two CVec copies
static inline s32 IsNearXZ(const Vec& p, const Vec& q)
{
	CVec a(p);
	CVec b(q);
	b.y = 0.0f;
	a.y = 0.0f;
	if (11.5f < PSVECDistance(&a, &b)) {
		return 0;
	}
	return 1;
}

/**
 * @note Address: stage04 .text 0x26E8
 * @note Size: 0x100
 */
extern "C" s32 CmdIsNearTrashbox(s32 cmd, s32 arg, s32* arg2)
{
	CGame* game;
	XObj* robot;
	XObj* box;

	if (trashboxIndex < 0) {
		return 0;
	}
	game  = &lbl_8025C400;
	robot = (XObj*)game->mPlayer;
	if (trashboxIndex != robot->_9D4) {
		return 0;
	}
	box = game->mObjects[trashboxIndex];
	return IsNearXZ(robot->_C8, box->_C8);
}
// CmdIsNearTrashbox

/**
 * @note Address: stage04 .text 0x27E8
 * @note Size: 0x9C
 */
extern "C" s32 CmdCancelTrash(s32 cmd, s32 arg, s32* arg2)
{
	XObj* robot = (XObj*)lbl_8025C400.mPlayer;

	if (robot->_A64 != NULL) {
		robot->_A48 = 6;
	}
	if (trashObj != NULL && (trashObj->_228 & 1)) {
		trashObj->vf54();
		trashObj = NULL;
	}
	return 0;
}

/**
 * @note Address: stage04 .text 0x2884
 * @note Size: 0x2C
 */
extern "C" s32 CmdEndTrash(s32 cmd, s32 arg, s32* arg2)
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
extern "C" s32 CmdGetTrashResult(s32 cmd, s32 arg, s32* arg2)
{
	return trashResult;
}

/**
 * @note Address: stage04 .text 0x28C0
 * @note Size: 0xA8
 */
extern "C" s32 CmdStartTrash(s32 cmd, s32 arg, s32* arg2)
{
	CGame* game     = &lbl_8025C400;
	f32 scale       = arg2[2] / 100.0f;
	s32 idx         = arg2[0];
	s32 num         = arg2[1];
	trashTarget     = game->mObjects[idx];
	trashStackNum   = num;
	trashStackScale = scale;
	if (trashTarget != NULL) {
		trashResult = 0;
		trashState  = 0;
		trashActive = 1;
	}
	return 0;
}
