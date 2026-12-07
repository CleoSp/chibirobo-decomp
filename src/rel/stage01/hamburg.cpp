#include "Version.h"
#include "game/hsd_jobj.h"
#include "game/ut.h"
#include "game/cparticle.h"
#include "game/cgame.h"
#include "game/gmath.h"

extern "C" {
f32 PSVECDistance(const Vec* a, const Vec* b);
double atan2(double y, double x);
double cos(double x);
double sin(double x);
}

struct Stage01Actor;

struct Stage01ActorKind {
	s32 _00; // _00
	s32 _04; // _04
	s32 _08; // _08
	s32 _0C; // _0C
};

struct Stage01KindRef {
	Vec GetSize() const;

	Stage01ActorKind* mKind; // _00
};

// non-virtual base, so the vtable pointer ends up at _34
struct Stage01ActorBase {
	HSD_JObj* _00;      // _00
	u8 _04[0x34 - 0x4]; // _04
};

struct Stage01ActorVirt : public Stage01ActorBase {
	virtual void vf_08();                                                              // _08
	virtual void vf_0C();                                                              // _0C
	virtual void vf_10(f32 y, s32 arg);                                                // _10
	virtual void vf_14();                                                              // _14
	virtual void vf_18();                                                              // _18
	virtual void vf_1C();                                                              // _1C
	virtual void vf_20();                                                              // _20
	virtual void vf_24();                                                              // _24
	virtual void vf_28();                                                              // _28
	virtual void vf_2C(f32 rot, s32 arg);                                              // _2C
	virtual void vf_30();                                                              // _30
	virtual void vf_34();                                                              // _34
	virtual void vf_38();                                                              // _38
	virtual void vf_3C();                                                              // _3C
	virtual void vf_40();                                                              // _40
	virtual void vf_44();                                                              // _44
	virtual void vf_48();                                                              // _48
	virtual void vf_4C();                                                              // _4C
	virtual void vf_50();                                                              // _50
	virtual void vf_54();                                                              // _54
	virtual void vf_58();                                                              // _58
	virtual void vf_5C();                                                              // _5C
	virtual void vf_60();                                                              // _60
	virtual void vf_64();                                                              // _64
	virtual void vf_68(s32 arg, f32 x, f32 y, f32 z);                                  // _68
	virtual void vf_6C();                                                              // _6C
	virtual void vf_70();                                                              // _70
	virtual void vf_74();                                                              // _74
	virtual void vf_78(Vec* pos, f32 f);                                               // _78
	virtual void vf_7C();                                                              // _7C
	virtual void vf_80(s32 a, s32 b, s32 c, s32 d, s32 e, f32 f, f32 g, f32 h, f32 i); // _80
	                                                                                   // _34 vtable
};

struct Stage01Actor : public Stage01ActorVirt {
	Stage01KindRef& GetKindRef();
	Vec* GetPos();

#if defined(VERSION_JP)
	u8 _38[0xC0 - 0x38]; // _38
#else
	u8 _38[0xC8 - 0x38]; // _38
#endif
	Vec _C8;                // _C8 (JP: _C0)
	u8 _D4[0x4];            // _D4 (JP: _CC)
	Vec _D8;                // _D8 (JP: _D0)
	u8 _E4[0xFC - 0xE4];    // _E4 (JP: _DC)
	f32 _FC;                // _FC (JP: _F4)
	u8 _100[0x158 - 0x100]; // _100 (JP: _F8)
	s32 _158;               // _158 (JP: _150)
	u8 _15C[0x228 - 0x15C]; // _15C (JP: _154)
	u64 _228;               // _228 (JP: _220)
	u8 _230[0x238 - 0x230]; // _230 (JP: _228)
	Stage01KindRef _238;    // _238 (JP: _230)
	u8 _23C[0x258 - 0x23C]; // _23C (JP: _234)
	s32 _258;               // _258 (JP: _250)
#if defined(VERSION_JP)
	u8 _254[0xA34 - 0x254]; // _254
#else
	u8 _25C[0xA44 - 0x25C]; // _25C
#endif
	u8 _A44[0x4];           // _A44 (JP: _A34)
	s32 _A48;               // _A48 (JP: _A38)
	u8 _A4C[0xA64 - 0xA4C]; // _A4C (JP: _A3C)
	Stage01Actor* _A64;     // _A64 (JP: _A54)
};

struct HamDish;

struct HamObj {
	typedef void (HamObj::*StateFunc)();

	void StateStackLand();
	void StatePutDown();
	void StateSlide();
	void StateFlip();

	Vec* GetPos();
	Stage01Actor* GetActor();
	f32 GetStackHeight();

	void SetState(StateFunc func)
	{
		mState     = func;
		mStateTime = 0;
	}

	void StartSlide(f32 speed, f32 f, f32 angle)
	{
		if (mState != &HamObj::StateFlip) {
			_18 = angle;
			_1C = speed;
			_20 = f;
			SetState(&HamObj::StateSlide);
		}
	}

	void SetRot(f32 rot)
	{
		_10 = rot;
		mActor->vf_2C(_10, 0);
	}

	HamObj* _00;          // _00
	Stage01Actor* mActor; // _04
	s32 _08;              // _08
	s32 _0C;              // _0C
	f32 _10;              // _10
	f32 _14;              // _14
	f32 _18;              // _18
	f32 _1C;              // _1C
	f32 _20;              // _20
	s32 _24;              // _24
	s32 _28[2];           // _28
	s32 _30;              // _30
	HamDish* _34;         // _34
	u8 _38;               // _38
	HSD_Generator* _3C;   // _3C
	StateFunc mState;     // _40
	s32 mStateTime;       // _4C
};

struct HamDish {
	Stage01Actor* _00; // _00
	s32 _04;           // _04
	HamObj* _08[4];    // _08
};

#define STAGE01_PLAYER    ((Stage01Actor*)lbl_8025C400.mPlayer)
#define STAGE01_ACTORS    ((Stage01Actor**)lbl_8025C400.mObjects)
#define STAGE01_OBJ_5D080 (&lbl_8025C400._5D080)
#define STAGE01_PARTICLE  ((CParticle*)lbl_8025C400.mParticle)
#define STAGE01_OBJ_8F38  ((void*)lbl_8025C400.mInfoScrn)
#define STAGE01_SOUND     ((void*)&lbl_8025C400.mSound)

extern "C" {
s32 fn_8001DF00(void* obj, Vec* pos, s32 arg);
void fn_8001E1A4(void* obj, s32 id, s32 time);
void fn_8001E468(void* obj, s32 id, s32 arg, s32 arg2);
void fn_8001E660(void* obj, s32 id);
s32 fn_8001E6C8(void* obj, s32 id);
void fn_8001E904(void* obj, s32 id, s32 arg);
void fn_80068B48(void* obj);
void fn_80068B70(void* obj);
Stage01Actor* fn_8007F570(void* obj, s16 id);
s32 fn_800D4FE8(void* obj);
void psKillAllParticle(void);

// ana.cpp
void DrawAnas(void);
void UpdateAnas(u32 arg);
void InitAnas(void);
s32 CmdAttachAnaToRobo(s32 cmd, s32 count, s32* args);
s32 CmdSetAnaRotY(s32 cmd, s32 count, s32* args);
s32 CmdSetAnaJObj(s32 cmd, s32 count, s32* args);
s32 CmdPlantTane(s32 cmd, s32 count, s32* args);
s32 CmdFindNearestAna(s32 cmd, s32 count, s32* args);
s32 CmdSetTutiAna(s32 cmd, s32 count, s32* args);
s32 CmdAddAna(s32 cmd, s32 count, s32* args);

s32 CmdPlaySoundAtActor(s32 cmd, s32 count, s32* args);
s32 CmdCheckYakiResult(s32 cmd, s32 count, s32* args);
s32 CmdPlayYakiSound(s32 cmd, s32 count, s32* args);
s32 CmdSetYakiRates(s32 cmd, s32 count, s32* args);
s32 CmdGetHamDishCount(s32 cmd, s32 count, s32* args);
s32 CmdExitHamburg(s32 cmd, s32 count, s32* args);
s32 CmdGetHeldHamObjId(s32 cmd, s32 count, s32* args);
s32 CmdGetYakiTime(s32 cmd, s32 count, s32* args);
s32 CmdPutHeldHamObjOnDish(s32 cmd, s32 count, s32* args);
s32 CmdPutDownHamObj(s32 cmd, s32 count, s32* args);
s32 CmdSetHamObjRot(s32 cmd, s32 count, s32* args);
s32 CmdGetFreeHamObjId(s32 cmd, s32 count, s32* args);
s32 CmdRespawnHamObj(s32 cmd, s32 count, s32* args);
s32 CmdPushHamObj(s32 cmd, s32 count, s32* args);
s32 CmdFlipHamburg(s32 cmd, s32 count, s32* args);
s32 CmdGetFacingHamburgId(s32 cmd, s32 count, s32* args);
s32 CmdRegisterHamObjs(s32 cmd, s32 count, s32* args);
s32 CmdRegisterHamDishes(s32 cmd, s32 count, s32* args);
s32 CmdGetHamObjKind(s32 cmd, s32 count, s32* args);
s32 CmdInitHamburg(s32 cmd, s32 count, s32* args);
s32 fn_4_5E0(s32 cmd, s32 count, s32* args);
s32 fn_4_5E8(s32 cmd, s32 count, s32* args);
s32 fn_4_5F0(s32 cmd, s32 count, s32* args);
s32 fn_4_5F8(s32 cmd, s32 count, s32* args);
s32 fn_4_600(s32 cmd, s32 count, s32* args);
s32 fn_4_608(s32 cmd, s32 count, s32* args);
void DrawStage(u32 arg);
void DrawStageHud(u32 arg);
void UpdateStage(u32 arg);
void InitStage(u32 arg);
s32 CheckYakiResult(void);
void AddTempActor(s32 id);
void ClearTempActors(void);
HamDish* FindHamDish(s32 id);
HamDish* RegisterHamDish(s32 id);
s32 CountHamDishObjs(HamDish* group);
void SetYakiRates(u8* data);
s32 PutHeldHamObjOnDish(s32 id);
bool HamObj_CheckSlideHit(HamObj* slot);
void UpdateHamPickupFlags(void);
HamObj* FindFreeHamObj(void);
HamObj* FindFacingHamburg(void);
HamObj* FindHamObjByActor(Stage01Actor* actor);
HamObj* FindHamObj(s32 id);
HamObj* RegisterHamObj(s32 id);
void ExitHamburg(void);
void InitHamburg(void);
void UpdateHamObjs(u32 arg);
void ResetYakiRates(void);
void PlayYakiSound(void);
void GetPos(HamObj* slot);
void GetSize(HamObj* slot);
void GetStackHeight(HamObj* slot);
void HamObj_SetRot(HamObj* slot, f32 angle);
void HamObj_StartPutDown(HamObj* slot);
void HamObj_Respawn(HamObj* slot);
void HamObj_StartSlide(HamObj* slot, f32 a, f32 b, f32 angle);
void HamObj_StartFlip(HamObj* slot, u32 time);
void HamObj_Update(HamObj* slot, u32 step);
void HamObj_LowerStack(HamObj* slot);
s32 HSD_Randi(s32 max);
}

typedef void (*RelSlotFunc)(u32 arg);
typedef s32 (*RelCmdFunc)(s32 cmd, s32 count, s32* args);

extern "C" {
RelSlotFunc _prolog_slots[7] = { InitStage, UpdateStage, DrawStage, NULL, DrawStageHud, NULL, NULL };
RelCmdFunc _prolog_cmds[]    = {
    fn_4_608,
    fn_4_600,
    fn_4_5F8,
    fn_4_5F0,
    fn_4_5E8,
    fn_4_5E0,
    CmdInitHamburg,
    CmdGetHamObjKind,
    CmdRegisterHamDishes,
    CmdRegisterHamObjs,
    CmdGetFacingHamburgId,
    CmdFlipHamburg,
    CmdPushHamObj,
    CmdRespawnHamObj,
    CmdGetFreeHamObjId,
    CmdSetHamObjRot,
    CmdPutDownHamObj,
    CmdPutHeldHamObjOnDish,
    CmdGetYakiTime,
    CmdGetHeldHamObjId,
    CmdExitHamburg,
    CmdGetHamDishCount,
    CmdAddAna,
    CmdSetTutiAna,
    CmdFindNearestAna,
    CmdPlantTane,
    CmdSetAnaJObj,
    CmdSetYakiRates,
    CmdSetAnaRotY,
    CmdPlayYakiSound,
    CmdAttachAnaToRobo,
    CmdCheckYakiResult,
    CmdPlaySoundAtActor,
};
}

// zero vec, only used to seed GetSize
static Vec lbl_4_bss_0;
static f32 yakiRates[6];
static u32 yakiLoopLevel;
static u8 playerOffGasPlate;
static u8 yakiSoundPlayed;
static HamObj hamObjs[9];
static Stage01Actor* gasPlate;
static HamDish hamDishes[4];
static Stage01Actor* tempActors[4];
static CStatus yakiResultFlags;
static u8 putDownActive;

// todo: cleanup
static inline HSD_JObj* FindChild(HSD_JObj* jobj, s32 index)
{
	if (jobj == NULL) {
		return NULL;
	}
	jobj = jobj == NULL ? NULL : jobj->child;
	for (; index > 0; index--) {
		jobj = jobj == NULL ? NULL : jobj->next;
		if (jobj == NULL) {
			return NULL;
		}
	}
	return jobj;
}

static inline bool IsActive(Stage01Actor* actor)
{
	if (actor == NULL) {
		return false;
	}
	if (!(actor->_228 & 0x10000)) {
		return false;
	}
	return true;
}

static inline bool IsHeld(Stage01Actor* actor)
{
	Stage01Actor* player = STAGE01_PLAYER;
	bool held            = false;
	if (player->_A48 != 0 && player->_A64 == actor) {
		held = true;
	}
	return held;
}

static inline bool IsOnGasPlate(Stage01Actor* actor)
{
	f32 x = actor->_C8.x;
	f32 z = actor->_C8.z;
	if (x < -289.0f || -239.0f < x || z < 21.4f || 62.6f < z) {
		return false;
	}
	return true;
}

// todo: copied inline, clean up
inline f32 HSD_AObjGetCurrFrame(HSD_AObj* aobj)
{
	((aobj) ? ((void)0) : __assert("aobj.h", 149, "aobj"));
	return aobj->curr_frame;
}

static inline bool IsOnTopOf(HamObj* slot, HamObj* base)
{
	return slot->_00 != NULL ? base->_08 == slot->_00->_08 : false;
}

static inline bool IsSamePos(const Vec& a, Vec b)
{
	return a.x == b.x && a.y == b.y && a.z == b.z;
}

static inline HamObj* FindHamObjByActorInline(Stage01Actor* actor)
{
	s32 i;
	if (actor == NULL) {
		return NULL;
	}
	for (i = 0; i < 9; i++) {
		Stage01Actor* current = hamObjs[i].mActor;
		if (current != NULL && current->_258 == actor->_258) {
			return &hamObjs[i];
		}
	}
	return NULL;
}

static inline bool IsLeavingGasPlate(HamObj* slot)
{
	f32 x = slot->mActor->_C8.x;
	f32 z = slot->mActor->_C8.z;
	if ((62.6f < z && 0.0f < (f32)cos(slot->_18)) || (z < 21.4f && (f32)cos(slot->_18) < 0.0f)
	    || (-239.0f < x && 0.0f < (f32)sin(slot->_18)) || (x < -289.0f && (f32)sin(slot->_18) < 0.0f)) {
		return true;
	}
	return false;
}

inline Vec* HamObj::GetPos()
{
	return mActor->GetPos();
}

inline Vec Stage01KindRef::GetSize() const
{
	Vec size = lbl_4_bss_0;
	size.x   = mKind->_04 / 100.0f;
	size.y   = mKind->_08 / 100.0f;
	size.z   = mKind->_0C / 100.0f;
	return size;
}

inline Stage01KindRef& Stage01Actor::GetKindRef()
{
	return _238;
}

inline Stage01Actor* HamObj::GetActor()
{
	return mActor;
}

inline Vec* Stage01Actor::GetPos()
{
	return &_C8;
}

inline f32 HamObj::GetStackHeight()
{
	return GetActor()->GetKindRef().GetSize().y + 2.0f * _30;
}

// yaw on the XZ plane
static inline f32 AngleFrom(const Vec* from, const Vec* to)
{
	return atan2(to->x - from->x, to->z - from->z);
}

static inline HamObj* FindStackBase(Vec pos, s32 id, s32 level, f32 maxDist)
{
	u32 i;
	HamObj* best = NULL;

	for (i = 0; i < ARRAY_SIZE(hamObjs); i++) {
		HamObj* other = &hamObjs[i];
		if (IsActive(other->mActor) && id != other->_08 && level == other->_30 && other->_34 == NULL && !IsHeld(other->mActor)) {
			pos.y    = other->mActor->_C8.y;
			f32 dist = PSVECDistance(&other->mActor->_C8, &pos);
			if (dist < maxDist) {
				best    = other;
				maxDist = dist;
			}
		}
	}
	return best;
}

/**
 * @note Address: stage01 .text 0x0
 * @note Size: 0x90
 */
extern "C" s32 CmdPlaySoundAtActor(s32 cmd, s32 count, s32* args)
{
	Stage01Actor* actor = STAGE01_ACTORS[args[1]];
	Vec pos             = actor->_C8;
	s32 id              = args[0];
	fn_8001E904(STAGE01_SOUND, id, fn_8001DF00(STAGE01_SOUND, &pos, 0));
	return 0;
}

/**
 * @note Address: stage01 .text 0x90
 * @note Size: 0x20
 */
extern "C" s32 CmdCheckYakiResult(s32 cmd, s32 count, s32* args)
{
	return CheckYakiResult();
}

/**
 * @note Address: stage01 .text 0xB0
 * @note Size: 0x24
 */
extern "C" s32 CmdPlayYakiSound(s32 cmd, s32 count, s32* args)
{
	PlayYakiSound();
	return 0;
}

/**
 * @note Address: stage01 .text 0xD4
 * @note Size: 0x28
 */
extern "C" s32 CmdSetYakiRates(s32 cmd, s32 count, s32* args)
{
	SetYakiRates((u8*)args[0]);
	return 0;
}

/**
 * @note Address: stage01 .text 0xFC
 * @note Size: 0x38
 */
extern "C" s32 CmdGetHamDishCount(s32 cmd, s32 count, s32* args)
{
	HamDish* group = FindHamDish(args[0]);
	if (group != NULL) {
		return CountHamDishObjs(group);
	}
	return 0;
}

/**
 * @note Address: stage01 .text 0x134
 * @note Size: 0x24
 */
extern "C" s32 CmdExitHamburg(s32 cmd, s32 count, s32* args)
{
	ExitHamburg();
	return 1;
}

/**
 * @note Address: stage01 .text 0x158
 * @note Size: 0x48
 */
extern "C" s32 CmdGetHeldHamObjId(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObjByActor(STAGE01_PLAYER->_A64);
	if (slot != NULL) {
		return slot->_08;
	}
	return -1;
}

/**
 * @note Address: stage01 .text 0x1A0
 * @note Size: 0x50
 */
extern "C" s32 CmdGetYakiTime(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObj(args[0]);
	if (slot != NULL) {
		return slot->_28[args[1]];
	}
	return -1;
}

/**
 * @note Address: stage01 .text 0x1F0
 * @note Size: 0x24
 */
extern "C" s32 CmdPutHeldHamObjOnDish(s32 cmd, s32 count, s32* args)
{
	return PutHeldHamObjOnDish(args[0]);
}

/**
 * @note Address: stage01 .text 0x214
 * @note Size: 0x90
 */
extern "C" s32 CmdPutDownHamObj(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObj(args[0]);
	s32 i;
	if (slot == NULL) {
		return -1;
	}

	ClearTempActors();
	for (i = 1; i < count; i++) {
		AddTempActor(args[i]);
	}
	HamObj_StartPutDown(slot);
	return 0;
}

/**
 * @note Address: stage01 .text 0x2A4
 * @note Size: 0x78
 */
extern "C" s32 CmdSetHamObjRot(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObj(args[0]);
	if (slot == NULL) {
		return -1;
	}
	HamObj_SetRot(slot, DEG2RAD * args[1]);
	return 0;
}

/**
 * @note Address: stage01 .text 0x31C
 * @note Size: 0x34
 */
extern "C" s32 CmdGetFreeHamObjId(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindFreeHamObj();
	if (slot != NULL) {
		return slot->_08;
	}
	return -1;
}

/**
 * @note Address: stage01 .text 0x350
 * @note Size: 0x3C
 */
extern "C" s32 CmdRespawnHamObj(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObj(args[0]);
	if (slot == NULL) {
		return 0;
	}
	HamObj_Respawn(slot);
	return 1;
}

/**
 * @note Address: stage01 .text 0x38C
 * @note Size: 0xB8
 */
extern "C" s32 CmdPushHamObj(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObj(args[0]);
	if (slot == NULL) {
		return 0;
	}

	f32 angle = atan2(slot->mActor->_C8.x - STAGE01_PLAYER->_C8.x, slot->mActor->_C8.z - STAGE01_PLAYER->_C8.z);
	HamObj_StartSlide(slot, args[1], 0.2f, angle);
	return 1;
}

/**
 * @note Address: stage01 .text 0x444
 * @note Size: 0x44
 */
extern "C" s32 CmdFlipHamburg(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObj(args[0]);
	if (slot != NULL) {
		HamObj_StartFlip(slot, args[1]);
	}
	return 1;
}

/**
 * @note Address: stage01 .text 0x488
 * @note Size: 0x34
 */
extern "C" s32 CmdGetFacingHamburgId(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindFacingHamburg();
	if (slot != NULL) {
		return slot->_08;
	}
	return -1;
}

/**
 * @note Address: stage01 .text 0x4BC
 * @note Size: 0x60
 */
extern "C" s32 CmdRegisterHamObjs(s32 cmd, s32 count, s32* args)
{
	s32 i;
	for (i = 0; i < count; i++) {
		RegisterHamObj(args[i]);
	}
	return 1;
}

/**
 * @note Address: stage01 .text 0x51C
 * @note Size: 0x60
 */
extern "C" s32 CmdRegisterHamDishes(s32 cmd, s32 count, s32* args)
{
	s32 i;
	for (i = 0; i < count; i++) {
		RegisterHamDish(args[i]);
	}
	return 1;
}

/**
 * @note Address: stage01 .text 0x57C
 * @note Size: 0x40
 */
extern "C" s32 CmdGetHamObjKind(s32 cmd, s32 count, s32* args)
{
	HamObj* slot = FindHamObj(args[0]);
	if (slot != NULL) {
		return slot->mActor->_238.mKind->_00;
	}
	return -1;
}

/**
 * @note Address: stage01 .text 0x5BC
 * @note Size: 0x24
 */
extern "C" s32 CmdInitHamburg(s32 cmd, s32 count, s32* args)
{
	InitHamburg();
	return 0;
}

/**
 * @note Address: stage01 .text 0x5E0
 * @note Size: 0x8
 */
extern "C" s32 fn_4_5E0(s32 cmd, s32 count, s32* args)
{
	return 0;
}

/**
 * @note Address: stage01 .text 0x5E8
 * @note Size: 0x8
 */
extern "C" s32 fn_4_5E8(s32 cmd, s32 count, s32* args)
{
	return 0;
}

/**
 * @note Address: stage01 .text 0x5F0
 * @note Size: 0x8
 */
extern "C" s32 fn_4_5F0(s32 cmd, s32 count, s32* args)
{
	return 0;
}

/**
 * @note Address: stage01 .text 0x5F8
 * @note Size: 0x8
 */
extern "C" s32 fn_4_5F8(s32 cmd, s32 count, s32* args)
{
	return 0;
}

/**
 * @note Address: stage01 .text 0x600
 * @note Size: 0x8
 */
extern "C" s32 fn_4_600(s32 cmd, s32 count, s32* args)
{
	return 0;
}

/**
 * @note Address: stage01 .text 0x608
 * @note Size: 0x8
 */
extern "C" s32 fn_4_608(s32 cmd, s32 count, s32* args)
{
	return 0;
}

/**
 * @note Address: stage01 .text 0x610
 * @note Size: 0x20
 */
extern "C" void DrawStage(u32 arg)
{
	DrawAnas();
}

/**
 * @note Address: stage01 .text 0x630
 * @note Size: 0x4
 */
extern "C" void DrawStageHud(u32 arg)
{
}

/**
 * @note Address: stage01 .text 0x634
 * @note Size: 0x218
 */
extern "C" void UpdateStage(u32 arg)
{
	Vec pos;

	UpdateHamObjs(arg);
	UpdateAnas(arg);

	pos.x = -92.52f;
	pos.y = 75.87f;
	pos.z = -165.98f;
	if (fn_8001E6C8(STAGE01_SOUND, 0x40016)) {
		fn_8001E468(STAGE01_SOUND, 0x40016, fn_8001DF00(STAGE01_SOUND, &pos, 3), 0);
	}
	if (fn_8001E6C8(STAGE01_SOUND, 0x40017)) {
		fn_8001E468(STAGE01_SOUND, 0x40017, fn_8001DF00(STAGE01_SOUND, &pos, 3), 0);
	}
	if (fn_8001E6C8(STAGE01_SOUND, 0x40018)) {
		fn_8001E468(STAGE01_SOUND, 0x40018, fn_8001DF00(STAGE01_SOUND, &pos, 3), 0);
	}
	if (fn_8001E6C8(STAGE01_SOUND, 0x40019)) {
		fn_8001E468(STAGE01_SOUND, 0x40019, fn_8001DF00(STAGE01_SOUND, &pos, 3), 0);
	}

	pos.x = -281.1f;
	pos.y = 76.14f;
	pos.z = 110.23f;
	if (fn_8001E6C8(STAGE01_SOUND, 0x4000E)) {
		fn_8001E468(STAGE01_SOUND, 0x4000E, fn_8001DF00(STAGE01_SOUND, &pos, 2), 0);
	}
	if (fn_8001E6C8(STAGE01_SOUND, 0x40010)) {
		fn_8001E468(STAGE01_SOUND, 0x40010, fn_8001DF00(STAGE01_SOUND, &pos, 2), 0);
	}
}

/**
 * @note Address: stage01 .text 0x84C
 * @note Size: 0x24
 */
extern "C" void InitStage(u32 arg)
{
	ResetYakiRates();
	InitAnas();
}

/**
 * @note Address: stage01 .text 0x870
 * @note Size: 0x280
 */
extern "C" s32 CheckYakiResult(void)
{
	s32 i;
	s32 result;
	Stage01Actor* player;
	HamObj* slot;

	if (*STAGE01_OBJ_5D080 != NULL) {
		return 0;
	}

	player = STAGE01_PLAYER;
	if (player->_C8.x < -295.0f || -225.0 < player->_C8.x || player->_C8.z < 10.0f || 74.0f < player->_C8.z) {
		return 9;
	}

	result = 0;
	if (result == 0 && !(yakiResultFlags.mFlags & 2)) {
		slot = hamObjs;
		for (i = 0; i < 9 && result == 0; i++, slot++) {
			if (IsActive(slot->mActor) && slot->mActor->_238.mKind->_00 == 0x1F9 && slot->_28[0] / 600 + 1 >= 3
			    && slot->_28[1] / 600 + 1 >= 3) {
				result = 1;
			}
		}
		if (result != 0) {
			yakiResultFlags.mFlags |= 2;
		}
	}

	if (result == 0 && !(yakiResultFlags.mFlags & 4)) {
		slot = hamObjs;
		for (i = 0; i < 9 && result == 0; i++, slot++) {
			if (IsActive(slot->mActor) && slot->mActor->_238.mKind->_00 == 0x1F9
			    && (slot->_28[0] / 600 + 1 >= 5 || slot->_28[1] / 600 + 1 >= 5)) {
				result = 2;
			}
		}
		if (result != 0) {
			yakiResultFlags.mFlags |= 4;
		}
	}
	return result;
}

// CheckYakiResult

/**
 * @note Address: stage01 .text 0xAF0
 * @note Size: 0xA4
 */
extern "C" void AddTempActor(s32 id)
{
	s32 i;
	for (i = 0; i < 4; i++) {
		if (tempActors[i] == NULL) {
			Stage01Actor* actor;
			if (*STAGE01_OBJ_5D080 != NULL) {
				actor = fn_8007F570(STAGE01_OBJ_5D080, id);
			} else {
				actor = NULL;
			}
			tempActors[i] = actor;
			tempActors[i]->_228 |= 0x10000;
			return;
		}
	}
}

/**
 * @note Address: stage01 .text 0xB94
 * @note Size: 0xBC
 */
extern "C" void ClearTempActors(void)
{
	s32 i;
	for (i = 0; i < 4; i++) {
		if (tempActors[i] != NULL) {
			tempActors[i]->_228 &= ~0x10000ULL;
			tempActors[i] = NULL;
		}
	}
}

/**
 * @note Address: stage01 .text 0xC50
 * @note Size: 0x54
 */
extern "C" HamDish* FindHamDish(s32 id)
{
	s32 i;
	for (i = 0; i < 4; i++) {
		if (hamDishes[i]._00 != NULL && id == hamDishes[i]._04) {
			return &hamDishes[i];
		}
	}
	return NULL;
}

/**
 * @note Address: stage01 .text 0xCA4
 * @note Size: 0xDC
 */
extern "C" HamDish* RegisterHamDish(s32 id)
{
	s32 i;
	HamDish* group = FindHamDish(id);
	if (group != NULL) {
		return group;
	}

	for (i = 0; i < 4; i++) {
		if (hamDishes[i]._00 == NULL) {
			group         = &hamDishes[i];
			group->_04    = id;
			group->_00    = STAGE01_ACTORS[id];
			group->_08[0] = NULL;
			group->_08[1] = NULL;
			group->_08[2] = NULL;
			group->_08[3] = NULL;
			return group;
		}
	}
	return NULL;
}

/**
 * @note Address: stage01 .text 0xD80
 * @note Size: 0x58
 */
extern "C" s32 CountHamDishObjs(HamDish* group)
{
	s32 i;
	for (i = 0; i < 4; i++) {
		if (group->_08[i] == NULL) {
			return i;
		}
	}
	return 4;
}

/**
 * @note Address: stage01 .text 0xDD8
 * @note Size: 0x180
 */
extern "C" void SetYakiRates(u8* data)
{
	s32 i;
	for (i = 0; i < 5; i++) {
		yakiRates[i + 1] = (s32)(data[0] + data[1] * 0x100 + data[2] * 0x10000 + data[3] * 0x1000000) / 100.0f;
		data += 4;
	}
}

/**
 * @note Address: stage01 .text 0xF58
 * @note Size: 0x174
 */
extern "C" s32 PutHeldHamObjOnDish(s32 id)
{
	s32 i;
	Stage01Actor* player = STAGE01_PLAYER;
	HamObj* slot;
	HamDish* group;

	if (fn_800D4FE8(player->_A44)) {
		return -1;
	}

	slot = FindHamObjByActorInline(player->_A64);
	if (slot == NULL) {
		return -1;
	}

	group     = FindHamDish(id);
	slot->_34 = group;
	for (i = 0; i < 4; i++) {
		if (group->_08[i] == NULL) {
			group->_08[i] = slot;
			break;
		}
	}

	if (player->_A48 == 4) {
		player->_A48 = 6;
	}
	return slot->_08;
}

// PutHeldHamObjOnDish

/**
 * @note Address: stage01 .text 0x10CC
 * @note Size: 0x3B0
 */
extern "C" bool HamObj_CheckSlideHit(HamObj* slot)
{
	HamObj* best = FindStackBase(slot->mActor->_C8, slot->_08, slot->_30, 10.0f);

	if (best != NULL) {
		f32 angle = AngleFrom(&slot->mActor->_C8, &best->mActor->_C8);
		f32 c     = cos(angle - slot->_18);
		if ((f32)cos(45.0) < c) {
			f32 speed;
			angle = AngleFrom(&slot->mActor->_C8, &best->mActor->_C8);
			speed = slot->_1C * 0.5f;
			if (10.0f < speed) {
				speed = 10.0f;
			}
			best->StartSlide(speed, slot->_20, angle);
			if (IsOnGasPlate(slot->mActor)) {
				return true;
			}
		}
	}

	if (IsLeavingGasPlate(slot)) {
		return true;
	}
	return false;
}

// HamObj_CheckSlideHit

/**
 * @note Address: stage01 .text 0x147C
 * @note Size: 0x2E4
 */
extern "C" void UpdateHamPickupFlags(void)
{
	u32 i;
	u32 j;

	putDownActive = 0;
	for (i = 0; i < ARRAY_SIZE(hamObjs); i++) {
		HamObj* slot = &hamObjs[i];
		if (!IsActive(slot->mActor)) {
			continue;
		}
		if (slot->_34 != NULL) {
			slot->mActor->_228 &= ~0x100000000ULL;
			slot->mActor->_228 &= ~0x10000000000ULL;
		} else {
			Vec pos      = slot->mActor->_C8;
			HamObj* best = NULL;
			s32 id       = slot->_08;
			s32 level    = slot->_30 + 1;
			f32 bestDist = 7.0f;
			for (j = 0; j < ARRAY_SIZE(hamObjs); j++) {
				HamObj* other = &hamObjs[j];
				if (IsActive(other->mActor) && id != other->_08 && level == other->_30 && other->_34 == NULL && !IsHeld(other->mActor)) {
					pos.y    = other->mActor->_C8.y;
					f32 dist = PSVECDistance(&other->mActor->_C8, &pos);
					if (dist < bestDist) {
						best     = other;
						bestDist = dist;
					}
				}
			}
			if (best == NULL) {
				slot->mActor->_228 |= 0x100000000ULL;
			}
		}
	}
	ClearTempActors();
}

// UpdateHamPickupFlags

/**
 * @note Address: stage01 .text 0x1760
 * @note Size: 0x8C
 */
extern "C" HamObj* FindFreeHamObj(void)
{
	s32 i;
	for (i = 0; i < 9; i++) {
		if (!IsActive(hamObjs[i].mActor)) {
			return &hamObjs[i];
		}
	}
	return NULL;
}

/**
 * @note Address: stage01 .text 0x17EC
 * @note Size: 0x1C8
 */
extern "C" HamObj* FindFacingHamburg(void)
{
	HamObj* best = NULL;
	f32 bestDist = 0.0f;
	u32 i;

	for (i = 0; i < 9; i++) {
		HamObj* slot        = &hamObjs[i];
		Stage01Actor* actor = slot->mActor;
		if (IsActive(actor) && (actor->_228 & 0x100000000ULL) && slot->_30 <= 0 && actor->_238.mKind->_00 == 0x1F9) {
			f32 dist  = PSVECDistance(&STAGE01_PLAYER->_C8, &actor->_C8);
			Vec* pos  = slot->GetPos();
			Vec* ppos = &STAGE01_PLAYER->_C8;
			f32 angle = atan2(pos->x - ppos->x, pos->z - ppos->z);
			f32 c     = cos(angle - STAGE01_PLAYER->_FC);
			if ((f32)cos(0.7853982f) < c && dist < 15.0f && (best == NULL || dist < bestDist)) {
				best     = slot;
				bestDist = dist;
			}
		}
	}
	return best;
}

// FindFacingHamburg

/**
 * @note Address: stage01 .text 0x19B4
 * @note Size: 0x68
 */
extern "C" HamObj* FindHamObjByActor(Stage01Actor* actor)
{
	return FindHamObjByActorInline(actor);
}

// FindHamObjByActor

/**
 * @note Address: stage01 .text 0x1A1C
 * @note Size: 0xD8
 */
extern "C" HamObj* FindHamObj(s32 id)
{
	s32 i;
	if (id < 0) {
		return FindHamObjByActorInline(STAGE01_PLAYER->_A64);
	}
	for (i = 0; i < 9; i++) {
		if (hamObjs[i].mActor != NULL && id == hamObjs[i]._08) {
			return &hamObjs[i];
		}
	}
	return NULL;
}

// FindHamObj

/**
 * @note Address: stage01 .text 0x1AF4
 * @note Size: 0x214
 */
extern "C" HamObj* RegisterHamObj(s32 id)
{
	s32 i;
	HamObj* slot = FindHamObj(id);
	if (slot != NULL) {
		return slot;
	}

	for (i = 0; i < 9; i++) {
		if (hamObjs[i].mActor == NULL) {
			slot         = &hamObjs[i];
			slot->_08    = id;
			slot->mActor = STAGE01_ACTORS[id];
			slot->_24    = 0;
			slot->_34    = NULL;
			slot->_00    = NULL;
			switch (slot->mActor->_238.mKind->_00) {
			case 0x1F9:
				slot->_28[1] = 0;
				slot->_28[0] = 0;
				slot->_0C    = 1;
				break;
			case 0x263:
				slot->_28[1] = 9999;
				slot->_28[0] = 9999;
				slot->_0C    = 2;
				break;
			case 0x264:
				slot->_28[1] = 9999;
				slot->_28[0] = 9999;
				slot->_0C    = 3;
				break;
			default:
				hamObjs[i]._0C = 0;
				break;
			}
			if (slot->mActor != NULL) {
				slot->mActor->_228 |= 0x100000000ULL;
				slot->mActor->_228 |= 0x10000000000ULL;
			}
			return slot;
		}
	}
	return NULL;
}

// RegisterHamObj

/**
 * @note Address: stage01 .text 0x1D08
 * @note Size: 0x108
 */
extern "C" void ExitHamburg(void)
{
	s32 i;

	if (gasPlate != NULL) {
		gasPlate->_228 |= 0x200000000ULL;
	}

	for (i = 0; i < ARRAY_SIZE(hamObjs); i++) {
		HamObj* slot = &hamObjs[i];
		if (slot->_3C != 0) {
			STAGE01_PARTICLE->Kill(slot->_3C);
		}
		slot->_08    = -1;
		slot->mActor = NULL;
		slot->mState = NULL;
		slot->_3C    = 0;
	}
	gasPlate = NULL;

	psKillAllParticle();
	fn_8001E660(STAGE01_SOUND, 0x4001C);
	fn_8001E660(STAGE01_SOUND, 0x4001D);
	fn_80068B48(STAGE01_OBJ_8F38);
}

/**
 * @note Address: stage01 .text 0x1E10
 * @note Size: 0x1B4
 */
extern "C" void InitHamburg(void)
{
	s32 i;
	s32 count;

	for (i = 0; i < ARRAY_SIZE(hamObjs); i++) {
		hamObjs[i]._08    = -1;
		hamObjs[i].mActor = NULL;
		hamObjs[i].mState = NULL;
		hamObjs[i]._3C    = 0;
	}

	for (i = 0; i < ARRAY_SIZE(hamDishes); i++) {
		hamDishes[i]._04 = -1;
		hamDishes[i]._00 = NULL;
	}

	CGame* game = &lbl_8025C400;
	count       = game->mObjectCount;
	gasPlate    = NULL;
	for (i = 0; gasPlate == NULL && i < count; i++) {
		Stage01Actor* actor = (Stage01Actor*)game->mObjects[i];
		if ((actor->_228 & 1) && actor->_238.mKind->_00 == 0x200) {
			gasPlate = actor;
		}
	}
	if (gasPlate != NULL) {
		gasPlate->_228 &= ~0x200000000ULL;
	}

	for (i = 0; i < 4; i++) {
		tempActors[i] = NULL;
	}
	yakiResultFlags.mFlags = 0;
	putDownActive          = 0;
	fn_80068B70(STAGE01_OBJ_8F38);
}

// InitHamburg

/**
 * @note Address: stage01 .text 0x1FC4
 * @note Size: 0x234
 */
extern "C" void UpdateHamObjs(u32 arg)
{
	s32 i;

	if (gasPlate == NULL) {
		return;
	}

	Stage01Actor* player = STAGE01_PLAYER;
	f32 x                = player->_C8.x;
	f32 z                = player->_C8.z;
	if (x < -289.0f || -239.0f < x || z < 21.4f || 62.6f < z) {
		playerOffGasPlate = 1;
	} else {
		playerOffGasPlate = 0;
	}

	yakiLoopLevel = 0;
	for (i = 0; i < ARRAY_SIZE(hamObjs); i++) {
		if (IsActive(hamObjs[i].mActor)) {
			HamObj_Update(&hamObjs[i], arg);
		}
	}

	switch (yakiLoopLevel) {
	case 1:
		fn_8001E660(STAGE01_SOUND, 0x4001D);
		fn_8001E904(STAGE01_SOUND, 0x4001C, 0xFF);
		fn_8001E468(STAGE01_SOUND, 0x4001C, 0xFF, 0);
		break;
	case 2:
		fn_8001E660(STAGE01_SOUND, 0x4001C);
		fn_8001E904(STAGE01_SOUND, 0x4001D, 0xFF);
		fn_8001E468(STAGE01_SOUND, 0x4001D, 0xFF, 0);
		break;
	default:
		fn_8001E1A4(STAGE01_SOUND, 0x4001C, 600);
		fn_8001E1A4(STAGE01_SOUND, 0x4001D, 600);
		break;
	}
}

/**
 * @note Address: stage01 .text 0x21F8
 * @note Size: 0x28
 */
extern "C" void ResetYakiRates(void)
{
	s32 i;
	for (i = 0; i < 6; i++) {
		yakiRates[i] = 1.0f;
	}
}

/**
 * @note Address: stage01 .text 0x2220
 * @note Size: 0x48
 */
extern "C" void PlayYakiSound(void)
{
	fn_8001E904(STAGE01_SOUND, 0x4001B, 0xFF);
	yakiSoundPlayed = 1;
}

/**
 * @note Address: stage01 .text 0x2268
 * @note Size: 0xE8
 */
void HamObj::StateStackLand()
{
	f32 dist = PSVECDistance(&mActor->_C8, &mActor->_D8);
	if (HamObj_CheckSlideHit(this)) {
		mActor->vf_78(&mActor->_C8, 0.0f);
		SetState(NULL);
	} else if (dist <= 0.001f) {
		SetState(NULL);
	}
}

/**
 * @note Address: stage01 .text 0x2350
 * @note Size: 0x9C4
 */
void HamObj::StatePutDown()
{
	Stage01Actor* player = STAGE01_PLAYER;
	Vec pos;
	s32 level;

	switch (mStateTime) {
	case 0: {
		if (player->_A48 != 6 || player->_158 != 9) {
			break;
		}
		HSD_AObj* aobj = GetAObj(player->_00);
		f32 frame      = aobj != NULL ? HSD_AObjGetCurrFrame(aobj) : 0.0f;
		if (frame < 15.0f) {
			break;
		}

		if (IsHeld(mActor)) {
			STAGE01_PLAYER->_A64 = NULL;
		}
		mActor->_228 &= ~0x400000000000000ULL;
		_18 = player->_FC;
		_20 = 2.0f;
		pos = mActor->_C8;
		pos.x += 5.0f * (f32)sin(_18);
		pos.z += 5.0f * (f32)cos(_18);

		if (_34 != NULL) {
			fn_8001E904(STAGE01_SOUND, 0x4001E, 0xFF);
			pos.x = _34->_00->_C8.x;
			pos.y = _34->_00->_C8.y;
			pos.z = _34->_00->_C8.z;
			_30   = CountHamDishObjs(_34);
			pos.y = mActor->_238.GetSize().y + 2.0f * _30;
			mActor->vf_78(&pos, _20);
			SetState(NULL);
			STAGE01_PARTICLE->Kill(_3C);
			_3C = 0;
			UpdateHamPickupFlags();
			break;
		}

		if (_0C == 1) {
			PlayYakiSound();
		}

		for (level = 4; level >= 0; level--) {
			HamObj* base = FindStackBase(pos, _08, level, 5.0f);
			if (base != NULL) {
				pos.y     = base->mActor->_C8.y;
				base->_00 = this;
				_30       = base->_30 + 1;
				pos.y     = mActor->_238.GetSize().y + 2.0f * _30;
				mActor->vf_78(&pos, _20);
				SetState(&HamObj::StateStackLand);
				UpdateHamPickupFlags();
				return;
			}
		}

		UpdateHamPickupFlags();
		_30   = 0;
		pos.y = mActor->_238.GetSize().y + 2.0f * _30;
		mActor->vf_78(&pos, _20);
		mStateTime++;
		break;
	}
	case 1:
		if (PSVECDistance(&mActor->_C8, &mActor->_D8) <= 0.001f) {
			UpdateHamPickupFlags();
			if (IsOnGasPlate(mActor)) {
				pos   = mActor->_C8;
				pos.y = mActor->_238.GetSize().y;
				mActor->vf_78(&pos, 10.0f);
				StartSlide(5.0f, 0.2f, _18);
			} else {
				_30 = 1;
				SetState(NULL);
			}
		}
		break;
	}
}

// StatePutDown

/**
 * @note Address: stage01 .text 0x2D14
 * @note Size: 0x30C
 */
void HamObj::StateSlide()
{
	Vec pos;

	switch (mStateTime) {
	case 0:
		pos.x = mActor->_C8.x;
		pos.y = mActor->_C8.y;
		pos.z = mActor->_C8.z;
		pos.x += _1C * (f32)sin(_18);
		pos.y = mActor->_238.GetSize().y;
		pos.z += _1C * (f32)cos(_18);
		mActor->vf_78(&pos, _20);
		if (HamObj_CheckSlideHit(this)) {
			mActor->vf_78(&mActor->_C8, 0.0f);
			SetState(NULL);
		}
		if (mStateTime == 0) {
			mStateTime++;
		}
		break;
	case 1:
		if (HamObj_CheckSlideHit(this)) {
			mActor->vf_78(&mActor->_C8, 0.0f);
			SetState(NULL);
		} else if (IsSamePos(mActor->_C8, mActor->_D8)) {
			SetState(NULL);
		}
		if (_00 != NULL && 8.0f < PSVECDistance(&mActor->_C8, &_00->mActor->_C8)) {
			HamObj_LowerStack(_00);
			_00 = NULL;
		}
		break;
	}
}

/**
 * @note Address: stage01 .text 0x3020
 * @note Size: 0x21C
 */
void HamObj::StateFlip()
{
	switch (mStateTime) {
	case 0:
		if (0.0f < (f32)cos(HSD_JObjGetRotationZ(mActor->_00))) {
			_10 = PI;
		} else {
			_10 = 0.0f;
		}
		mStateTime++;
		break;
	case 1:
		_14 -= 1.0f;
		if (0.0f < _14) {
			f32 rot = HSD_JObjGetRotationZ(mActor->_00);
			mActor->vf_2C(rot + (_10 - rot) / _14, 0);
		} else {
			s32 level;
			PlayYakiSound();
			level = _28[_24] / 600;
			if (level >= 5) {
				level = 4;
			}
			mActor->vf_80(level, 0, 0, 0, 0, 0.0f, 1.0f, 0.0f, 10.0f);
			_24 = 1 - _24;
			SetState(NULL);
		}
		break;
	default:
		break;
	}
}

// StateFlip

/**
 * @note Address: stage01 .text 0x323C
 * @note Size: 0x52C
 */
extern "C" void HamObj_LowerStack(HamObj* slot)
{
	if (slot->_30 > 0) {
		slot->_30--;
		Vec pos = *slot->GetPos();
		pos.y   = slot->GetStackHeight();
		slot->GetActor()->vf_78(&pos, 0.1f);
		if (slot->_00 != NULL) {
			HamObj_LowerStack(slot->_00);
		}
	}
}

/**
 * @note Address: stage01 .text 0x3768
 * @note Size: 0xC
 */

/**
 * @note Address: stage01 .text 0x3774
 * @note Size: 0xBC
 */

/**
 * @note Address: stage01 .text 0x3830
 * @note Size: 0x8
 */

/**
 * @note Address: stage01 .text 0x3838
 * @note Size: 0x8
 */

/**
 * @note Address: stage01 .text 0x3840
 * @note Size: 0x8
 */

/**
 * @note Address: stage01 .text 0x3848
 * @note Size: 0xF0
 */

/**
 * @note Address: stage01 .text 0x3938
 * @note Size: 0x40
 */
extern "C" void HamObj_SetRot(HamObj* slot, f32 rot)
{
	slot->SetRot(rot);
}

/**
 * @note Address: stage01 .text 0x3978
 * @note Size: 0x148
 */
extern "C" void HamObj_StartPutDown(HamObj* slot)
{
	s32 i;
	Stage01Actor* player = STAGE01_PLAYER;

	if (IsHeld(slot->mActor)) {
		HamObj* other;
		putDownActive = 1;
		for (i = 0, other = hamObjs; i < 9; i++, other++) {
			if (IsActive(other->mActor)) {
				other->mActor->_228 &= ~0x100000000ULL;
				if (IsOnTopOf(other, slot)) {
					other->_00 = NULL;
				}
			}
		}
		slot->SetState(&HamObj::StatePutDown);
	} else if (player->_A48 == 4) {
		player->_A48 = 6;
	}
}

/**
 * @note Address: stage01 .text 0x3AC0
 * @note Size: 0x270
 */
extern "C" void HamObj_Respawn(HamObj* slot)
{
	if (putDownActive) {
		slot->mActor->_228 &= ~0x100000000ULL;
	}

	if (slot->_0C == 1) {
		slot->_24    = 0;
		slot->_28[1] = 0;
		slot->_28[0] = 0;
		PlayYakiSound();
	} else {
		fn_8001E904(STAGE01_SOUND, 0x4001E, 0xFF);
	}

	slot->mActor->vf_68(0, -231.8f, 77.5f, 50.0f);
	slot->mActor->vf_80(0, 0, 0, 0, 0, 0.0f, 1.0f, 0.0f, 10.0f);
	slot->SetRot(0.0f);

	f32 speed;
	f32 angle = DEG2RAD * (HSD_Randi(60) + 240);
	speed     = 30.0f + HSD_Randi(15);
	slot->StartSlide(speed, 0.5f, angle);
	slot->_38 = 1;
	slot->_30 = 0;
	slot->_00 = NULL;
}

/**
 * @note Address: stage01 .text 0x3D30
 * @note Size: 0x98
 */
extern "C" void HamObj_StartSlide(HamObj* slot, f32 speed, f32 f, f32 angle)
{
	slot->StartSlide(speed, f, angle);
}

/**
 * @note Address: stage01 .text 0x3DC8
 * @note Size: 0xA8
 */
extern "C" void HamObj_StartFlip(HamObj* slot, u32 time)
{
	slot->_14 = time;
	slot->_18 = atan2(slot->mActor->_C8.x - STAGE01_PLAYER->_C8.x, slot->mActor->_C8.z - STAGE01_PLAYER->_C8.z);
	slot->SetState(&HamObj::StateFlip);
}

// HamObj_StartFlip

/**
 * @note Address: stage01 .text 0x3E70
 * @note Size: 0x86C
 */
extern "C" void HamObj_Update(HamObj* slot, u32 step)
{
	if (!IsActive(slot->mActor)) {
		slot->_38 = 0;
	}

	if (slot->_0C == 1 && slot->_38 && slot->_30 == 0 && !IsHeld(slot->mActor)) {
		s32 oldLevel = slot->_28[slot->_24] / 600 + 1;
		f32 rate;
		if (oldLevel < 1 || oldLevel >= ARRAY_SIZE(yakiRates)) {
			rate = 1.0f;
		} else {
			rate = yakiRates[oldLevel];
		}
		slot->_28[slot->_24] += step * rate;

		s32 level = slot->_28[slot->_24] / 600 + 1;
		if (oldLevel > 5) {
			oldLevel = 5;
		}
		if (level > 5) {
			level = 5;
		}

		Vec scale;
		Vec pos;
		pos.x = slot->mActor->_C8.x;
		pos.y = slot->mActor->_C8.y;
		pos.z = slot->mActor->_C8.z;
		pos.y += 2.5f;
		scale.x = scale.y = scale.z = 1.0f;

		if (level < 4 && oldLevel < level) {
			static const Vec rot = { 0.0f, 0.0f, 0.0f };
			STAGE01_PARTICLE->CreateSRT(0x3A, 1, pos, scale, rot, 1);
		}
		if (level == 4) {
			if (slot->_28[slot->_24] % 180 == 0) {
				static const Vec rot = { 0.0f, 0.0f, 0.0f };
				STAGE01_PARTICLE->Kill(0x3B);
				STAGE01_PARTICLE->CreateSRT(0x3B, 1, pos, scale, rot, 1);
			}
		} else if (level >= 5) {
			if (slot->_28[slot->_24] % 120 == 0) {
				static const Vec rot = { 0.0f, 0.0f, 0.0f };
				STAGE01_PARTICLE->Kill(0x3B);
				STAGE01_PARTICLE->CreateSRT(0x3B, 1, pos, scale, rot, 1);
			}
		}

		if (yakiLoopLevel < 1) {
			yakiLoopLevel = 1;
		}
		if (level >= 4) {
			yakiLoopLevel = 2;
		}

		if (slot->_3C == 0) {
			static const s32 path[] = { 0 };
			HSD_JObj* jobj          = FindChild(slot->mActor->_00, path[0]);
			slot->_3C               = STAGE01_PARTICLE->Create(0x78, 0, jobj, 1);
		}
	}

	if (slot->mState != NULL) {
		(slot->*(slot->mState))();
	} else if (slot->_38 && slot->_34 == NULL) {
		f32 angle = atan2(-263.9f - slot->mActor->_C8.x, 42.0f - slot->mActor->_C8.z);
		if (!IsOnGasPlate(slot->mActor)) {
			slot->StartSlide(5.0f, 0.2f, angle);
			slot->_30 = 0;
		} else if (slot->_30 == 0 && playerOffGasPlate) {
			if (PSVECDistance(&STAGE01_PLAYER->_C8, &slot->mActor->_C8) < 8.0f) {
				slot->StartSlide(5.0f, 0.2f, angle);
			}
		} else if (slot->mActor->_238.GetSize().y + 2.0f * slot->_30 < slot->mActor->_C8.y) {
			slot->StartSlide(0.0f, 0.5f, angle);
		}

		if (!putDownActive && !(slot->mActor->_228 & 0x100000000ULL) && (slot->_00 == NULL || slot->_30 == slot->_00->_30)) {
			slot->mActor->_228 |= 0x100000000ULL;
		}
	}

	if (slot->_38 && slot->mActor->_C8.y < 77.5f) {
		slot->mActor->vf_10(78.0f, 0);
		slot->mActor->vf_2C(slot->_10, 0);
	}
}

// HamObj_Update

/**
 * @note Address: stage01 .text 0x46DC
 * @note Size: 0x4C
 */
// fn_4_46DC

/**
 * @note Address: stage01 .text 0x4728
 * @note Size: 0x48
 */
// fn_4_4728
