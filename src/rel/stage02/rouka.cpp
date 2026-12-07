#include "Version.h"
#include "game/hsd_jobj.h"
#include "game/ut.h"

extern "C" {
void PSMTXCopy(Mtx src, Mtx dst);
void PSMTXConcat(Mtx a, Mtx b, Mtx ab);
void PSMTXScale(Mtx m, f32 xS, f32 yS, f32 zS);
void PSMTXTrans(Mtx m, f32 xT, f32 yT, f32 zT);
void PSMTXMultVec(Mtx m, Vec* src, Vec* dst);
}

// CGame, accessed by offset
extern "C" u8 lbl_8025C400[];
#define GAME_AT(off) (lbl_8025C400 + (off))

// loaded model object, vtable at 0x34
class XObj {
public:
	HSD_JObj* jobj; // _00
	u8 _04[0x30];   // _04
	virtual void vf08();
	virtual void vf0C();
	virtual void vf10();
	virtual void vf14();
	virtual void vf18();
	virtual void vf1C();
	virtual void vf20();
	virtual void vf24();
	virtual void vf28();
	virtual void vf2C();
	virtual void vf30();
	virtual void vf34();
	virtual void vf38();
	virtual void vf3C();
	virtual void vf40();
	virtual void vf44();
	virtual void vf48();
	virtual void vf4C();
	virtual void vf50();
	virtual void vf54();
	virtual void vf58();
	virtual void vf5C();
	virtual void vf60();
	virtual void vf64();
	virtual void vf68();
	virtual void vf6C();
	virtual void vf70();
	virtual void vf74();
	virtual void vf78();
	virtual void vf7C();
	virtual void vf80(s32 a, s32 b, f32 c, f32 d, f32 e, f32 f, s32 g, s32 h, s32 i);
#if defined(VERSION_JP)
	u8 _38[0x88]; // _38
#else
	u8 _38[0x90]; // _38
#endif
	u8 _C8[0x90];   // _C8 (JP: _C0)
	s32 _158;       // _158 (JP: _150)
	u8 _15C[0xCC];  // _15C (JP: _154)
	u64 _228;       // _228 (JP: _220)
	u8 _230[0x8];   // _230 (JP: _228)
	s32* _238;      // _238 (JP: _230)
	u8 _23C[0x5D4]; // _23C (JP: _234)
	s32 _810;       // _810 (JP: _808)
	struct {
		s32 type; // _00
		s16 _04;  // _04
		s16 _06;  // _06
	} _814[16];   // _814 (JP: _80C)
};

// takes the first free slot in the request ring
inline void XObj_PushRequest(XObj* obj)
{
	s32 i;
	for (i = 0; i < 16; i++) {
		s32 idx = (obj->_810 + i) % 16;
		if (obj->_814[idx].type == -1) {
			obj->_814[idx].type = 3;
			obj->_814[idx]._04  = 0;
			obj->_814[idx]._06  = 100;
			break;
		}
	}
}

class CamInfo {
public:
	CamInfo(s32* values) { m_values = values; }
	virtual ~CamInfo() { }
	void Set(s32 idx, s32 value) { m_values[idx] = value; }

	s32* m_values; // _04
};

class CInterfaceCameraAction {
public:
	CVec _00;    // _00
	CVec _10;    // _10
	CVec _20;    // _20
	u8 _30[0xC]; // _30
	CInterfaceCameraAction() { }
	virtual ~CInterfaceCameraAction() { }
	virtual void vf0C();
	virtual void vf10() = 0;
	virtual void vf14();
	virtual void vf18();
	virtual void vf1C();
	virtual void vf20();
	virtual void vf24();
	virtual void vf28();
	virtual void vf2C(f32 x, f32 y, f32 z);
	virtual void vf30();
	virtual void vf34();
	virtual void vf38();
	virtual void vf3C(Vec* pos);
	virtual void vf40();
	virtual void vf44();
	virtual void vf48(f32 v);
};

namespace Car {

class CCameraActionCar : public CInterfaceCameraAction {
public:
	CCameraActionCar()
	{
		_40   = NULL;
		_44.x = _44.y = _44.z = 0.0f;
		_50.x = _50.y = _50.z = 0.0f;
	}
	virtual ~CCameraActionCar() { }
	virtual void vf10();

	void SetTarget(Vec pos) { _50 = pos; }
	void SetOffset(Vec pos) { _44 = pos; }

	MtxPtr _40;  // _40
	Vec _44;     // _44
	Vec _50;     // _50
	u8 _5C[0xC]; // _5C
};

class CarRoot {
public:
	virtual void Update(u32 arg);
	virtual void vf0C();
	virtual void vf10();

	void Register(XObj* a, XObj* b, XObj* c);

	XObj* _04; // _04
	XObj* _08; // _08
	XObj* _0C; // _0C
	f32 _10;   // _10
	f32 _14;   // _14
	f32 _18;   // _18
	Mtx _1C;   // _1C
	Mtx _4C;   // _4C
	u8 _7C;    // _7C
	u8 _7D;    // _7D
};

class PlayerCarRoot : public CarRoot {
public:
	virtual void Update(u32 arg);
	virtual void vf10();
	virtual void vf14();

	f32 _80; // _80
};

// prints "Car::Init"
void Init(void);

} // namespace Car

struct RoboView {
	u8 _00[0x980];    // _00
	u32 _980;         // _980
	u8 _984[0x12470]; // _984
	s32 _12DF4;       // _12DF4
};

struct Stage02Main {
	u8 _00[0x9860];        // _00
	XObj* mObjects[0x400]; // _9860
	s32 mObjectCount;      // _A860
};

#define MAIN() ((Stage02Main*)lbl_8025C400)

struct ObjTable {
	void* _00; // _00
};

#define OBJ_TABLE() ((ObjTable*)GAME_AT(0x5D080))
#define GAME_OBJ()  (*(RoboView**)GAME_AT(0x96BC))
#if defined(VERSION_JP)
#define SOUND() GAME_AT(0xE713C)
#else
#define SOUND() GAME_AT(0xE7E24)
#endif

static XObj* takiObj;
static Car::CCameraActionCar carCamera;

// see game/cmotioncontrolcamera.h
class CMotionControlCamera {
public:
	void ChangeAction(CInterfaceCameraAction* action);
};
static Car::PlayerCarRoot playerCar;
static Car::CarRoot racerCar;
static u8 carsStarted;
static Vec carCameraTrail[32];
static u32 carCameraTrailIndex;
static u8* carParams;
static u8* carSoundCues;

extern "C" {
void* fn_8007F570(void* table, s16 id);
void fn_801439C0(void* p, s32* info);
void fn_801468FC(void* p);
void fn_801469A8(void* p, s32 v);
void fn_800F53F8(s32 v);
s32 fn_8001E6C8(void* p, s32 id);
void fn_8001E904(void* p, s32 id, s32 v);
void HSD_AudioSFXSetPanByID(s32 id, s32 v);
s32 fn_8001DF00(void* p, void* q, s32 v);
void fn_8001E468(void* p, s32 id, s32 v, s32 w);
void fn_8001E660(void* p, s32 id);
void fn_8001E1A4(void* p, s32 a, s32 b);

// fighter.cpp
s32 ShowCenterPanel(s32 a, s32 b);
s32 ShowLowerPanel(s32 a);
void InitPilotNwing(void* a, void* b, void* c, void* d);
s32 GetShotEvent(void);
s32 EndFighter(void);
s32 TakeDestroyedMatoId(void);
s32 GetScore(void);
u32 GetTimeLeft(void);
f32 GetFighterProgress(void);
void SetSoundCueTable(s32 v);
void SetFighterParams(s32 v);
void SetSpeedRateTable(s32 v);
void AddMato(void* p);
void StartFighter(void* a, void* b, void* c);
void DrawFighterHud(void* p);
s32 DrawShots(void);
s32 fn_5_1E34(void);
void UpdateFighter(void* p);
void ClearFighterObjects(void);

s32 CmdGetTimer(s32 cmd, s32 argc, s32* argv);
s32 CmdSetTimer(s32 cmd, s32 argc, s32* argv);
s32 CmdSetTimerRunning(s32 cmd, s32 argc, s32* argv);
s32 CmdShowTimer(s32 cmd, s32 argc, s32* argv);
s32 CmdSetCarData(s32 cmd, s32 argc, s32* argv);
s32 CmdTerminateCars(s32 cmd, s32 argc, s32* argv);
s32 CmdGetCarState(s32 cmd, s32 argc, s32* argv);
s32 CmdStartCars(s32 cmd, s32 argc, s32* argv);
s32 CmdRegisterCar(s32 cmd, s32 argc, s32* argv);
s32 CmdClearCamInfo(s32 cmd, s32 argc, s32* argv);
s32 CmdSetCamInfo(s32 cmd, s32 argc, s32* argv);
s32 CmdClearObjFlagList(s32 cmd, s32 argc, s32* argv);
s32 CmdAddObjFlagList(s32 cmd, s32 argc, s32* argv);
s32 CmdSetJunkUnkoFlag(s32 cmd, s32 argc, s32* argv);
s32 CmdShowFighterCenterPanel(s32 cmd, s32 argc, s32* argv);
s32 CmdShowFighterLowerPanel(s32 cmd, s32 argc, s32* argv);
s32 CmdRegisterFighterLink(s32 cmd, s32 argc, s32* argv);
s32 CmdGetFighterEvent(s32 cmd, s32 argc, s32* argv);
s32 CmdQueryFighter(s32 cmd, s32 argc, s32* argv);
s32 CmdSetFighterData(s32 cmd, s32 argc, s32* argv);
s32 CmdEndFighter(s32 cmd, s32 argc, s32* argv);
s32 CmdAddMato(s32 cmd, s32 argc, s32* argv);
s32 CmdStartFighter(s32 cmd, s32 argc, s32* argv);
void ExitStage(void* arg);
void DrawStageHud(void* arg);
void DrawStageEffects(void* arg);
void DrawStage(void* arg);
void UpdateStage(void* arg);
void InitStage(void* arg);
void RestoreDefaultCamera(void);
void Terminate(void);
s32 GetPlayerCarFrame(void);
s32 GetPlayerCarResult(void);
void SetCarSoundCues(u8* data);
void SetCarParams(u8* data);
void DrawCarHud(void* arg);
void UpdateCars(u32 arg);
void StartCars(void);
void StartCarCamera(void);
s32 RegisterCar(XObj* a, XObj* b, XObj* c);
void Car_PlayerCarRoot_Update(Car::PlayerCarRoot* car, u32 arg);
void Car_PlayerCarRoot_Start(Car::PlayerCarRoot* car);
void Car_PlayerCarRoot_Clear(Car::PlayerCarRoot* car);
void Car_CarRoot_Brake(Car::CarRoot* car);
void Car_CarRoot_Update(Car::CarRoot* car, u32 arg);
void Car_CCameraActionCar_Update(Car::CCameraActionCar* cam);
void Car_CarRoot_Start(Car::CarRoot* car);
s32 Car_CCameraActionCar_GetMode(Car::CCameraActionCar* cam);
s32 Car_CCameraActionCar_GetFlags(Car::CCameraActionCar* cam);
f32 Car_CCameraActionCar_GetEaseDivisor(Car::CCameraActionCar* cam);
}

inline XObj* ObjTable_Find(ObjTable* table, s16 id)
{
	return table->_00 != NULL ? (XObj*)fn_8007F570(table, id) : NULL;
}

// little endian ints out of a loaded data file
inline s32 ReadS32LE(u8* p)
{
	if (p != NULL) {
		return p[0] + p[1] * 0x100 + p[2] * 0x10000 + p[3] * 0x1000000;
	}
	return 0;
}

// todo: copied inline, clean up
inline f32 HSD_AObjGetEndFrame(HSD_AObj* aobj)
{
	((aobj) ? ((void)0) : __assert("aobj.h", 171, "aobj"));
	return aobj->end_frame;
}

// clears the three user matrix bits copy_mtx sets, real name unknown
inline void JObjInline1199(HSD_JObj* jobj)
{
	JOBJ_H_ASSERT(1199, jobj);
	jobj->flags &= ~0x3800000;
	HSD_JObjSetMtxDirty(jobj);
}

inline void Car::CarRoot::Register(XObj* a, XObj* b, XObj* c)
{
	OSReport("Car::Register\n");
	_04 = a;
	_08 = b;
	_0C = c;
	a->_228 |= 0x10000;
	_08->_228 &= ~0x10000ULL;
	_10 = 0.0f;
	_14 = 0.0f;
	_18 = 1.0f;
	_7C = 0;
	_7D = 0;
}

// inline virtuals in the original, so direct calls get inlined
inline void CarRoot_Brake(Car::CarRoot* car)
{
	car->_7C = 1;
	car->_04->vf80(2, 0, 0.0f, 1.0f, 0.0f, 10.0f, 0, 0, 0);
	XObj_PushRequest(car->_04);
}

inline void CarRoot_Start(Car::CarRoot* car)
{
	car->_7D = 1;
}

inline void PlayerCarRoot_Start(Car::PlayerCarRoot* car)
{
	car->_7D = 1;
	fn_8001E904(SOUND(), 0x2000D, 0xFF);
}

// body of Car::Init, inlined into Terminate
inline void Car_Init(void)
{
	OSReport("Car::Init\n");
	playerCar._08       = NULL;
	playerCar._04       = NULL;
	playerCar._80       = 0.0f;
	racerCar._08        = NULL;
	racerCar._04        = NULL;
	carsStarted         = 0;
	carCameraTrailIndex = 0;
	carParams           = NULL;
}

typedef void (*RelSlotFunc)(void* arg);
typedef s32 (*RelCmdFunc)(s32 cmd, s32 argc, s32* argv);

extern "C" {
RelSlotFunc _prolog_slots[7] = {
	InitStage, UpdateStage, DrawStage, DrawStageEffects, DrawStageHud, NULL, ExitStage,
};
RelCmdFunc _prolog_cmds[] = {
	CmdStartFighter,
	CmdAddMato,
	CmdEndFighter,
	CmdSetFighterData,
	CmdQueryFighter,
	CmdAddObjFlagList,
	CmdClearObjFlagList,
	CmdSetCamInfo,
	CmdClearCamInfo,
	CmdGetFighterEvent,
	CmdRegisterFighterLink,
	CmdRegisterCar,
	CmdStartCars,
	CmdGetCarState,
	CmdTerminateCars,
	CmdShowTimer,
	CmdSetTimerRunning,
	CmdSetTimer,
	CmdGetTimer,
	CmdSetCarData,
	CmdShowFighterLowerPanel,
	CmdShowFighterCenterPanel,
	CmdSetJunkUnkoFlag,
};
}

/**
 * @note Address: stage02 .text 0x6484
 * @note Size: 0x38
 */
extern "C" s32 CmdClearCamInfo(s32 cmd, s32 argc, s32* argv)
{
	fn_801439C0(*(void**)GAME_AT(0xE7DFC), NULL);
	return 0;
}

/**
 * @note Address: stage02 .text 0x64BC
 * @note Size: 0x154
 */
extern "C" s32 CmdSetCamInfo(s32 cmd, s32 argc, s32* argv)
{
	s32 info[8];
	{
		CamInfo c(info);
		c.Set(1, 0);
	}
	{
		CamInfo c(info);
		c.Set(2, 79300);
	}
	{
		CamInfo c(info);
		c.Set(3, 0);
	}
	{
		CamInfo c(info);
		c.Set(4, 1);
	}
	{
		CamInfo c(info);
		c.Set(5, 10000);
	}
	{
		CamInfo c(info);
		c.Set(6, 0);
	}
	{
		CamInfo c(info);
		c.Set(7, 6000);
	}
	fn_801439C0(*(void**)GAME_AT(0xE7DFC), info);
	return 0;
}

/**
 * @note Address: stage02 .text 0x6610
 * @note Size: 0x48
 */
// fn_5_6610

/**
 * @note Address: stage02 .text 0x6658
 * @note Size: 0x34
 */
extern "C" s32 CmdClearObjFlagList(s32 cmd, s32 argc, s32* argv)
{
	fn_801468FC(*(void**)GAME_AT(0xE7DFC));
	return 0;
}

/**
 * @note Address: stage02 .text 0x668C
 * @note Size: 0x78
 */
extern "C" s32 CmdAddObjFlagList(s32 cmd, s32 argc, s32* argv)
{
	s32 i;
	for (i = 0; i < argc; i++) {
		fn_801469A8(*(void**)GAME_AT(0xE7DFC), argv[i]);
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x6704
 * @note Size: 0x40
 */
extern "C" s32 CmdSetJunkUnkoFlag(s32 cmd, s32 argc, s32* argv)
{
	if (argv[0] != 0) {
		fn_800F53F8(1);
	} else {
		fn_800F53F8(0);
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x6744
 * @note Size: 0x48
 */
extern "C" s32 CmdShowFighterCenterPanel(s32 cmd, s32 argc, s32* argv)
{
	if (argv[0] != 0) {
		ShowCenterPanel(1, argv[1]);
	} else {
		ShowCenterPanel(0, 0);
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x678C
 * @note Size: 0x40
 */
extern "C" s32 CmdShowFighterLowerPanel(s32 cmd, s32 argc, s32* argv)
{
	if (argv[0] != 0) {
		ShowLowerPanel(1);
	} else {
		ShowLowerPanel(0);
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x67CC
 * @note Size: 0xBC
 */
extern "C" s32 CmdRegisterFighterLink(s32 cmd, s32 argc, s32* argv)
{
	XObj* objs[4];
	u32 i;

	objs[0] = NULL;
	objs[1] = NULL;
	objs[2] = NULL;
	objs[3] = NULL;
	for (i = 0; i < 4 && (s32)i - 1 < argc; i++) {
		objs[i] = ObjTable_Find(OBJ_TABLE(), argv[i]);
	}
	InitPilotNwing(objs[0], objs[1], objs[2], objs[3]);
	return 0;
}

// CmdRegisterFighterLink

/**
 * @note Address: stage02 .text 0x6888
 * @note Size: 0x20
 */
extern "C" s32 CmdGetFighterEvent(s32 cmd, s32 argc, s32* argv)
{
	return GetShotEvent();
}

/**
 * @note Address: stage02 .text 0x68A8
 * @note Size: 0xEC
 */
extern "C" s32 CmdQueryFighter(s32 cmd, s32 argc, s32* argv)
{
	s32 percent = GetFighterProgress() * 100.0f;
	u32 flag    = GetTimeLeft();

	switch (argv[0]) {
	case 0:
		if (percent < 100 && flag != 0) {
			return 1;
		}
		return 0;
	case 1:
		return GetScore();
		break;
	case 2:
		return flag;
	case 3:
		return percent * 100;
	case 4:
		return TakeDestroyedMatoId();
	}
	if (argv[0] == 0) {
		return GetFighterProgress() * 100.0f;
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x6994
 * @note Size: 0x68
 */
extern "C" s32 CmdSetFighterData(s32 cmd, s32 argc, s32* argv)
{
	switch (argv[0]) {
	case 0:
		SetSpeedRateTable(argv[1]);
		SetFighterParams(argv[2]);
		if (argc >= 4) {
			SetSoundCueTable(argv[3]);
		}
		break;
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x69FC
 * @note Size: 0x24
 */
extern "C" s32 CmdEndFighter(s32 cmd, s32 argc, s32* argv)
{
	EndFighter();
	return 0;
}

/**
 * @note Address: stage02 .text 0x6A20
 * @note Size: 0x80
 */
extern "C" s32 CmdAddMato(s32 cmd, s32 argc, s32* argv)
{
	s32 i;
	for (i = 0; i < argc; i++) {
		AddMato(MAIN()->mObjects[argv[i]]);
	}
	return 0;
}

// CmdAddMato

/**
 * @note Address: stage02 .text 0x6AA0
 * @note Size: 0xFC
 */
extern "C" s32 CmdStartFighter(s32 cmd, s32 argc, s32* argv)
{
	XObj* objs[3];
	s32 i;
	u32 j;

	OSReport("args = ");
	for (i = 0; i < argc; i++) {
		OSReport("%d ", argv[i]);
	}
	OSReport("\n");
	for (j = 0; j < 3 && (s32)j - 1 < argc; j++) {
		objs[j] = ObjTable_Find(OBJ_TABLE(), argv[j]);
	}
	StartFighter(objs[0], objs[1], objs[2]);
	return 0;
}

/**
 * @note Address: stage02 .text 0x6B9C
 * @note Size: 0x24
 */
extern "C" void ExitStage(void* arg)
{
	EndFighter();
	RestoreDefaultCamera();
}

/**
 * @note Address: stage02 .text 0x6BC0
 * @note Size: 0x34
 */
extern "C" void DrawStageHud(void* arg)
{
	DrawFighterHud(arg);
	DrawCarHud(arg);
}

/**
 * @note Address: stage02 .text 0x6BF4
 * @note Size: 0x20
 */
extern "C" void DrawStageEffects(void* arg)
{
	DrawShots();
}

/**
 * @note Address: stage02 .text 0x6C14
 * @note Size: 0x20
 */
extern "C" void DrawStage(void* arg)
{
	fn_5_1E34();
}

/**
 * @note Address: stage02 .text 0x6C34
 * @note Size: 0x178
 */
extern "C" void UpdateStage(void* arg)
{
	UpdateFighter(arg);
	UpdateCars((u32)arg);
	if (takiObj != NULL) {
		if (takiObj->_158 == 0) {
			void* sound = SOUND();
			if (fn_8001E6C8(sound, 0x20019) == 0) {
				fn_8001E904(sound, 0x20019, 0xFF);
				HSD_AudioSFXSetPanByID(0x20019, 0);
			}
			if (fn_8001E6C8(sound, 0x2001A) == 0) {
				fn_8001E904(sound, 0x2001A, 0xFF);
				HSD_AudioSFXSetPanByID(0x2001A, 0xFE);
			}
			fn_8001E468(sound, 0x20019, fn_8001DF00(sound, takiObj->_C8, 1), 0);
			fn_8001E468(sound, 0x2001A, fn_8001DF00(sound, takiObj->_C8, 1), 0);
		} else {
			void* sound = SOUND();
			fn_8001E660(sound, 0x20019);
			fn_8001E660(sound, 0x2001A);
		}
	}
}

/**
 * @note Address: stage02 .text 0x6DAC
 * @note Size: 0xB0
 */
extern "C" void InitStage(void* arg)
{
	XObj* obj;
	s32 i;

	ClearFighterObjects();
	Car::Init();
	takiObj = NULL;
	for (i = 0; takiObj == NULL && i < MAIN()->mObjectCount; i++) {
		obj = MAIN()->mObjects[i];
		if ((obj->_228 & 1) != 0 && obj->_238[0] == 0x254) {
			takiObj = obj;
		}
	}
}

// InitStage

/**
 * @note Address: stage02 .text 0x6E5C
 * @note Size: 0xCC
 */
extern "C" void RestoreDefaultCamera(void)
{
	JObjInline1199(((XObj*)GAME_OBJ())->jobj);
	((CMotionControlCamera*)GAME_AT(0xE5D38))->ChangeAction(*(CInterfaceCameraAction**)GAME_AT(0xE5F0C));
}

/**
 * @note Address: stage02 .text 0x6F28
 * @note Size: 0x3DC
 */
extern "C" void Terminate(void)
{
	RoboView* game;

	OSReport("Terminate\n");
	JObjInline1199(playerCar._04->jobj);
	if (playerCar._0C != NULL) {
		JObjInline1199(playerCar._0C->jobj);
	}
	playerCar._7D = 0;
	playerCar._7C = 0;
	JObjInline1199(racerCar._04->jobj);
	if (racerCar._0C != NULL) {
		JObjInline1199(racerCar._0C->jobj);
	}
	racerCar._7D = 0;
	racerCar._7C = 0;
	game         = GAME_OBJ();
	game->_980   = 0;
	game->_980 |= 0x20000000;
	game->_980 |= 7;
	game->_12DF4 = 1;
	JObjInline1199(((XObj*)GAME_OBJ())->jobj);
	((CMotionControlCamera*)GAME_AT(0xE5D38))->ChangeAction(*(CInterfaceCameraAction**)GAME_AT(0xE5F0C));
	Car_Init();
}

// Terminate

/**
 * @note Address: stage02 .text 0x7304
 * @note Size: 0x30
 */
extern "C" s32 GetPlayerCarFrame(void)
{
	return 100.0f * playerCar._10;
}

/**
 * @note Address: stage02 .text 0x7334
 * @note Size: 0x144
 */
extern "C" s32 GetPlayerCarResult(void)
{
	CPad pad(0);
	HSD_AObj* aobj;
	f32 end;

	if (playerCar._7C && playerCar._18 <= 0.0f) {
		return 1;
	}
	aobj = GetAObj(playerCar._08->jobj);
	end  = aobj != NULL ? HSD_AObjGetEndFrame(aobj) : 0.0f;
	if (end <= playerCar._10) {
		return 2;
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x7478
 * @note Size: 0xC
 */
extern "C" void SetCarSoundCues(u8* data)
{
	carSoundCues = data;
}

/**
 * @note Address: stage02 .text 0x7484
 * @note Size: 0xC
 */
extern "C" void SetCarParams(u8* data)
{
	carParams = data;
}

/**
 * @note Address: stage02 .text 0x7490
 * @note Size: 0x4
 */
extern "C" void DrawCarHud(void* arg)
{
}

/**
 * @note Address: stage02 .text 0x7494
 * @note Size: 0x398
 */
extern "C" void UpdateCars(u32 arg)
{
	CPad pad(0);
	bool done;

	if (!carsStarted) {
		arg = 0;
	}
	if (playerCar._04 == NULL) {
		return;
	}
	if (racerCar._04 == NULL) {
		return;
	}
	Car_PlayerCarRoot_Update(&playerCar, arg);
	Car_CarRoot_Update(&racerCar, arg);
	if (!playerCar._7D) {
		done = false;
	} else {
		done = ReadS32LE(carParams + 4) <= playerCar._10;
	}
	if (done) {
		carCamera._40 = NULL;
	} else {
		Vec pos;
		s32 prev;
		pos.y = 0.0f;
		pos.z = 0.0f;
		pos.x = 0.0f;
		pos.y = 20.0f;
		PSMTXMultVec(playerCar._1C, &pos, &pos);
		carCameraTrail[carCameraTrailIndex] = pos;
		prev                                = carCameraTrailIndex - 10;
		if (prev < 0) {
			prev += 32;
		}
		CInterfaceCameraAction* cam = &carCamera;
		cam->vf2C(carCameraTrail[prev].x, carCameraTrail[prev].y, carCameraTrail[prev].z);
		if (++carCameraTrailIndex >= 32) {
			carCameraTrailIndex = 0;
		}
	}
	if (!racerCar._7C && ReadS32LE(carParams + 0xC) <= racerCar._10) {
		CarRoot_Brake(&racerCar);
	}
}

// UpdateCars

/**
 * @note Address: stage02 .text 0x782C
 * @note Size: 0x64
 */
extern "C" void StartCars(void)
{
	carsStarted = 1;
	PlayerCarRoot_Start(&playerCar);
	CarRoot_Start(&racerCar);
}

/**
 * @note Address: stage02 .text 0x7890
 * @note Size: 0x10C
 */
extern "C" void StartCarCamera(void)
{
	RoboView* game = GAME_OBJ();
	Vec v;

	game->_980 = 0;
	game->_980 |= 0x40000000;
	game->_12DF4 = 0;
	((CMotionControlCamera*)GAME_AT(0xE5D38))->ChangeAction(&carCamera);
	v.x = 0.0f;
	v.y = 30.0f;
	v.z = -120.0f;
	carCamera.SetTarget(v);
	v.x = 0.0f;
	v.y = 0.0f;
	v.z = 60.0f;
	carCamera.SetOffset(v);
	carCamera._40 = playerCar._1C;
}

/**
 * @note Address: stage02 .text 0x799C
 * @note Size: 0x19C
 */
extern "C" s32 RegisterCar(XObj* a, XObj* b, XObj* c)
{
	if (playerCar._04 == NULL) {
		playerCar.Register(a, b, c);
		return 1;
	}
	if (racerCar._04 == NULL) {
		racerCar.Register(a, b, c);
		return 2;
	}
	return 0;
}

/**
 * @note Address: stage02 .text 0x7B38
 * @note Size: 0x78
 */
void Car::Init(void)
{
	Car_Init();
}

/**
 * @note Address: stage02 .text 0x7BB0
 * @note Size: 0x3A8
 */
extern "C" void Car_PlayerCarRoot_Update(Car::PlayerCarRoot* car, u32 arg)
{
	s32 i;

	Car_CarRoot_Update(car, arg);
	if (!car->_7D) {
		return;
	}
	CPad pad(0);
	void* sound;
	if (!car->_7C && (pad.mPad->mTrigger & 0x200)) {
		car->vf0C();
		car->_80 = car->_10;
		sound    = SOUND();
		fn_8001E660(sound, 0x2000D);
		if (car->_80 < ReadS32LE(carParams + 8)) {
			fn_8001E904(sound, 0x2000E, 0xFF);
		} else {
			fn_8001E904(sound, 0x20011, 0xFF);
		}
	}
	sound = SOUND();
	for (i = 0; ReadS32LE(carSoundCues + i * 8) > 0; i++) {
		s32 frame = ReadS32LE(carSoundCues + i * 8);
		s32 id    = ReadS32LE(carSoundCues + (i * 2 + 1) * 4);
		if (car->_14 < frame && frame <= car->_10) {
			fn_8001E904(sound, id, 0xFF);
			if (id == 0x2001F) {
				fn_8001E1A4(sound, -0x10000, 20);
			} else if (id == 0x2000F) {
				fn_8001E660(sound, 0x2001F);
			}
		}
	}
	if (ReadS32LE(carParams + 4) <= car->_10) {
		car->_18 = 1.0f;
		if (car->_7C && car->_04->_158 != 4) {
			car->_04->vf80(4, 0, 0.0f, 1.0f, 0.0f, 10.0f, 0, 0, 0);
		}
	}
}

/**
 * @note Address: stage02 .text 0x7F58
 * @note Size: 0x44
 */
extern "C" void Car_PlayerCarRoot_Start(Car::PlayerCarRoot* car)
{
	PlayerCarRoot_Start(car);
}

/**
 * @note Address: stage02 .text 0x7F9C
 * @note Size: 0x1C
 */
extern "C" void Car_PlayerCarRoot_Clear(Car::PlayerCarRoot* car)
{
	car->_08 = NULL;
	car->_04 = NULL;
	car->_80 = 0.0f;
}

/**
 * @note Address: stage02 .text 0x7FB8
 * @note Size: 0xE8
 */
extern "C" void Car_CarRoot_Brake(Car::CarRoot* car)
{
	CarRoot_Brake(car);
}

// Car_CarRoot_Brake

/**
 * @note Address: stage02 .text 0x80A0
 * @note Size: 0x490
 */
inline HSD_JObj* Stage02_GetJObj(HSD_JObj* root, s32* path)
{
	HSD_JObj* jobj;
	s32 i;

	if (root == NULL) {
		return NULL;
	}
	jobj = HSD_JObjGetChild(root);
	for (i = 0; i < path[0]; i++) {
		jobj = HSD_JObjGetNext(jobj);
		if (jobj == NULL) {
			return NULL;
		}
	}
	return jobj;
}

extern "C" void Car_CarRoot_Update(Car::CarRoot* car, u32 arg)
{
	HSD_JObj* jobj;
	Mtx scale;
	Mtx m;

	if (car->_04 == NULL || car->_08 == NULL) {
		return;
	}
	s32 path[2] = { 0, 0 };
	jobj        = Stage02_GetJObj(car->_08->jobj, path);
	PSMTXScale(scale, 0.5f, 0.5f, 0.5f);
	PSMTXConcat(HSD_JObjGetMtxPtr(jobj), scale, car->_1C);
	HSD_JObjCopyMtx(car->_04->jobj, car->_1C);
	if (car->_0C != NULL) {
		PSMTXTrans(m, 3.75f, 5.0f, -1.0f);
		PSMTXConcat(car->_1C, m, car->_4C);
		HSD_JObjCopyMtx(car->_0C->jobj, car->_4C);
	}
	if (car->_7D) {
		car->_14 = car->_10;
		car->_10 = car->_18 * arg + car->_10;
	}
	car->_08->vf80(0, 1, car->_10, 1.0f, 0.0f, 10.0f, 0, 0, 0);
	if (!car->_7C) {
		car->_04->vf80(1, 1, car->_10, 1.0f, 0.0f, 10.0f, 0, 0, 0);
		return;
	}
	if (0.0f < car->_18) {
		f32 rate = car->_18 - ReadS32LE(carParams) / 1000.0f;
		if (rate < 0.0f) {
			rate = 0.0f;
		}
		car->_18 = rate;
	}
}

// Car_CarRoot_Update

/**
 * @note Address: stage02 .text 0x8530
 * @note Size: 0x74
 */
extern "C" void Car_CCameraActionCar_Update(Car::CCameraActionCar* cam)
{
	Vec pos;

	if (cam->_40 != NULL) {
		cam->vf48(40.0f);
		PSMTXMultVec(cam->_40, &cam->_44, &pos);
		cam->vf3C(&pos);
	}
}

/**
 * @note Address: stage02 .text 0x85A4
 * @note Size: 0xC
 */
extern "C" void Car_CarRoot_Start(Car::CarRoot* car)
{
	CarRoot_Start(car);
}

/**
 * @note Address: stage02 .text 0x85B0
 * @note Size: 0x98
 */
// fn_5_85B0

/**
 * @note Address: stage02 .text 0x8648
 * @note Size: 0x8
 */
extern "C" s32 Car_CCameraActionCar_GetMode(Car::CCameraActionCar* cam)
{
	return 0;
}

/**
 * @note Address: stage02 .text 0x8650
 * @note Size: 0x8
 */
extern "C" s32 Car_CCameraActionCar_GetFlags(Car::CCameraActionCar* cam)
{
	return 11;
}

/**
 * @note Address: stage02 .text 0x8658
 * @note Size: 0xC
 */
extern "C" f32 Car_CCameraActionCar_GetEaseDivisor(Car::CCameraActionCar* cam)
{
	return 0.1f;
}

/**
 * @note Address: stage02 .text 0x8664
 * @note Size: 0xB4
 */
// fn_5_8664
