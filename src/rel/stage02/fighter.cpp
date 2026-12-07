#include "game/hsd_jobj.h"
#include "game/ut.h"
#include "game/gmath.h"

extern "C" {
#include <dolphin/mtx/mtx.h>
#include <dolphin/mtx/vec.h>
#include <sysdolphin/random.h>
}

// dol functions
extern "C" u8 lbl_8025C400[];
extern "C" s32 fn_8001E6C8(void* se, s32 id);
extern "C" void fn_8001E904(void* se, s32 id, s32 vol);
extern "C" void fn_8019B56C(void* gx, s32 a, s32 b, s32 c, s32 d);
extern "C" void fn_80198258(void* game, s32 kind, s32 color, s32 color2, f32 x, f32 y, f32 z, f32 w, f32 h, f32 vx, f32 vy, f32 vz);

// CGame, with the fields past the symbol's 0xA6C30 size
#define GAME_FIELD(type, offset) (*(type*)(lbl_8025C400 + (offset)))

struct _GXTexObj {
	u32 dummy[8]; // _00
};

// copied as one block, so it's its own struct
struct UnkTexMtxs {
	Mtx _00;      // _00
	Mtx _30;      // _30
	u8 _60[0x60]; // _60
};

struct TPLDescriptor;

class CTexObj : public _GXTexObj {
public:
	u32 _20;        // _20
	u32 _24;        // _24
	u32 _28;        // _28
	u32 _2C;        // _2C
	u32 _30;        // _30
	u32 _34;        // _34
	s32 _38;        // _38
	UnkTexMtxs _3C; // _3C

	CTexObj() { }
	virtual ~CTexObj() { }

	CTexObj& Init(TPLDescriptor* desc, u32 tlutName);
};

// xobj style actor from the dol
struct UnkDolObjVtbl {
	u8 _00[0x80];                                                                                       // _00
	void (*_80)(void* obj, f32 frame, f32 rate, f32 start, f32 end, s32 a, s32 b, s32 c, s32 d, s32 e); // _80
	u8 _84[0x88];                                                                                       // _84
	void (*_10C)(void* obj, Vec* pos, f32* x, f32* y, f32* z, s32 flag);                                // _10C
	f32 (*_110)(void* obj);                                                                             // _110
	f32 (*_114)(void* obj);                                                                             // _114
	BOOL (*_118)(void* obj, f32 a, f32 b, f32* outA, f32* outB, s32 flag);                              // _118
};

struct UnkDolObj {
	HSD_JObj* _00;       // _00
	u8 _04[0x30];        // _04
	UnkDolObjVtbl* vtbl; // _34
	u8 _38[0x90];        // _38
	CVec _C8;            // _C8
	u8 _D8[0x150];       // _D8
	u64 _228;            // _228
	u8 _230[0x14];       // _230
	s32* _244;           // _244
	u8 _248[0x804];      // _248
	u32* _A4C;           // _A4C
	u8 _A50[0x1C];       // _A50
	u8 _A6C[0x100];      // _A6C
	s32 _B6C;            // _B6C
};

class CInterfaceCameraAction {
public:
	CVec _00; // _00
	CVec _10; // _10
	CVec _20; // _20
	f32 _30;  // _30
	f32 _34;  // _34
	s32 _38;  // _38

	virtual ~CInterfaceCameraAction() { }    // _08
	virtual void fn_5_C0() { }               // _0C
	virtual void Update(u32 step) = 0;       // _10
	virtual void fn_5_C8() { }               // _14
	virtual void fn_5_C4() { }               // _18
	virtual void Init() { }                  // _1C
	virtual void fn_5_CC() { }               // _20
	virtual void fn_5_D0() { }               // _24
	virtual void fn_5_D4() { }               // _28
	virtual void SetEye(f32 x, f32 y, f32 z) // _2C
	{
		_00.x = x;
		_00.y = y;
		_00.z = z;
	}
	virtual void SetInterest(f32 x, f32 y, f32 z) // _30
	{
		_10.x = x;
		_10.y = y;
		_10.z = z;
	}
	virtual void fn_5_1A0(f32 x, f32 y, f32 z) // _34
	{
		_20.x = x;
		_20.y = y;
		_20.z = z;
	}
	virtual void SetEye(Vec* v) { SetEye(v->x, v->y, v->z); }           // _38
	virtual void SetInterest(Vec* v) { SetInterest(v->x, v->y, v->z); } // _3C
	virtual void fn_5_168(Vec* v) { fn_5_1A0(v->x, v->y, v->z); }       // _40
	virtual void fn_5_1B0(f32 v) { _30 = v; }                           // _44
	virtual void SetFov(f32 v) { _34 = v; }                             // _48
	virtual void fn_5_1C0(f32 v) { _20.z = v; }                         // _4C
	virtual s32 GetMode() { return 0; }                                 // _50
	virtual s32 GetFlags() { return _38; }                              // _54
	virtual f32 GetEaseDivisor() { return 12.0f; }                      // _58
	virtual s32 fn_5_1C8() { return 0; }                                // _5C
	virtual s32 fn_5_1D0() { return 0; }                                // _60
};

inline Vec MakeVec(f32 x, f32 y, f32 z)
{
	Vec v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}

namespace fighter {

class CCameraActionFighter : public CInterfaceCameraAction {
public:
	CCameraActionFighter()
	{
		mTargetMtx        = NULL;
		mInterestOffset.x = mInterestOffset.y = mInterestOffset.z = 0.0f;
		mEyeOffset.x = mEyeOffset.y = mEyeOffset.z = 0.0f;
		mCenterView                                = true;
	}
	virtual ~CCameraActionFighter() { }

	void SetView(Vec eye, Vec interest, MtxPtr mtx)
	{
		mCenterView     = false;
		mEyeOffset      = eye;
		mInterestOffset = interest;
		mTargetMtx      = mtx;
	}

	virtual void Update(u32 step);
	virtual void Init() { mCenterView = false; }
	virtual s32 GetMode() { return 0; }
	virtual s32 GetFlags() { return 11; }
	virtual f32 GetEaseDivisor() { return 0.1f; }

	MtxPtr mTargetMtx;
	Vec mInterestOffset;
	Vec mEyeOffset;
	u8 _5C[0xC]; // _5C
	bool mCenterView;
};

} // namespace fighter

// one of the things dropped into the stage
struct Mato {
	Mato()
	{
		_04 = NULL;
		_00 = -1;
		_14 = 0xFFFFFFC8;
	}

	CVec GetPos() const { return _04->_C8; }

	s32 _00;              // _00
	UnkDolObj* _04;       // _04
	f32 _08;              // _08
	f32 _0C;              // _0C
	f32 _10;              // _10
	u32 _14;              // _14
	u8 _18;               // _18
	u8 _19;               // _19
	u8 _1A[0x2];          // _1A
	s32 _1C;              // _1C
	f32 _20;              // _20
	s32 _24;              // _24
	s32 _28;              // _28
	s32 _2C;              // _2C
	struct MatoList* _30; // _30
};

struct MatoList {
	s32 _00;        // _00
	Vec _04;        // _04
	s32 _10;        // _10
	s32 _14;        // _14
	f32 _18;        // _18
	u32 _1C;        // _1C
	s32 _20[2];     // _20
	Mato* _28;      // _28
	Mato _2C[0x50]; // _2C
};

struct Shot {
	Shot() { }
	~Shot() { }

	void Start(Vec from, Vec to, Mato* item)
	{
		s32 i;
		_00   = true;
		_04   = from;
		_10   = to;
		_1C   = from;
		_B0   = item;
		_34   = 60;
		_28.x = (_10.x - _04.x) / _34;
		_28.y = (_10.y - _04.y) / _34;
		_28.z = (_10.z - _04.z) / _34;
		for (i = 0; i < 10; i++) {
			_38[i] = _1C;
		}
	}

	u8 _00;      // _00
	u8 _01[0x3]; // _01
	Vec _04;     // _04
	Vec _10;     // _10
	Vec _1C;     // _1C
	Vec _28;     // _28
	s32 _34;     // _34
	Vec _38[10]; // _38
	Mato* _B0;   // _B0
	CStatus _B4; // _B4
};

// where the player is aiming and what's under it
struct FighterAim {
	Vec _00;   // _00
	f32 _0C;   // _0C
	f32 _10;   // _10
	f32 _14;   // _14
	Mato* _18; // _18
};

struct ShotList {
	void Add(Vec from, Vec to, Mato* item)
	{
		u32 i;
		for (i = 0; i < 5; i++) {
			if (!_00[i]._00) {
				break;
			}
		}
		if (i < 5) {
			_00[i].Start(from, to, item);
			fn_8001E904(lbl_8025C400 + 0xE7E24, 11, 0xFF);
		}
	}

	Shot _00[5]; // _00
	s32 _3AC;    // _3AC
	s32 _3B0;    // _3B0
};

struct Fighter {
	Fighter() { _F4._18 = NULL; }
	~Fighter() { }

	UnkDolObj* _00; // _00
	UnkDolObj* _04; // _04
	UnkDolObj* _08; // _08
	Mtx _0C;        // _0C
	Mtx _3C;        // _3C
	Mtx _6C;        // _6C
	f32 _9C;        // _9C
	f32 _A0;        // _A0
	f32 _A4;        // _A4
	f32 _A8;        // _A8
	f32 _AC;        // _AC
	u8* _B0;        // _B0
	u8* _B4;        // _B4
	u32 _B8;        // _B8
	u32 _BC;        // _BC
	u8 _C0[0x8];    // _C0
	Vec _C8;        // _C8
	u8 _D4[0xC];    // _D4
	f32 _E0;        // _E0
	f32 _E4;        // _E4
	f32 _E8;        // _E8
	f32 _EC;        // _EC
	s32 _F0;        // _F0
	FighterAim _F4; // _F4
	Mato* _110;     // _110
	ShotList _114;  // _114
};

struct PilotNwing {
	UnkDolObj* _00; // _00
	UnkDolObj* _04; // _04
	UnkDolObj* _08; // _08
	UnkDolObj* _0C; // _0C
	Mtx _10;        // _10
	Mtx _40;        // _40
	Mtx _70;        // _70
	f32 _A0;        // _A0
	f32 _A4;        // _A4
};

struct FighterPanels {
	s32 _00; // _00
	s32 _04; // _04
	f32 _08; // _08
	f32 _0C; // _0C
	s32 _10; // _10
	s32 _14; // _14
	s32 _18; // _18
	s32 _1C; // _1C
	s32 _20; // _20
};

// little endian words out of a loaded file
#define READ_LE32(p) (((u8*)(p))[0] + (((u8*)(p))[1] * 0x100) + (((u8*)(p))[2] * 0x10000) + (((u8*)(p))[3] * 0x1000000))
#define GET_LE32(p)  ((p) != NULL ? READ_LE32(p) : 0)

// todo: copied inline, clean up
inline f32 HSD_AObjGetEndFrame(void* aobj)
{
	((aobj) ? ((void)0) : __assert("aobj.h", 171, "aobj"));
	return ((f32*)aobj)[3];
}

extern "C" void GXProject(f32 x, f32 y, f32 z, Mtx mtx, f32* pm, f32* vp, f32* sx, f32* sy, f32* sz);
extern "C" u16 GXGetTexObjWidth(_GXTexObj* obj);
extern "C" u16 GXGetTexObjHeight(_GXTexObj* obj);
extern "C" void fn_8019B34C(void* gx, s32 a, s32 b);
extern "C" void fn_8019AFA0(void* gx, s32 mode);
extern "C" void fn_801990EC(void* game, Vec* pts, s32 color, s32 n);
extern "C" void fn_801992BC(void* game, s32 a, s32 color, s32 color2, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);
extern "C" void fn_80197800(void* game, CTexObj* tex, s32 c0, s32 c1, s32 c2, s32 c3, f32 x, f32 y, f32 z, f32 w, f32 h, f32 u, f32 v,
                            f32 rot);
extern "C" s32 FindStageIndexByName(const char* name);
extern "C" const char* GetLocalizedInterfaceText(s32 id);
extern "C" f32 fn_801968BC(void* game, const char* text, s32 a, f32 size);
extern "C" void fn_80197E90(void* game, s32 r, s32 g, s32 b, s32 a, f32 x, f32 y, f32 z, f32 w, f32 h, f32 u, f32 v, f32 rot);
extern "C" void fn_80196610(void* game, s32 color, const char* text, ...);
extern "C" f64 sin(f64 x);
extern "C" f64 cos(f64 x);

extern "C" void PSMTXTrans(Mtx m, f32 x, f32 y, f32 z);
extern "C" void PSMTXRotRad(Mtx m, char axis, f32 rad);
extern "C" f64 atan2(f64 y, f64 x);

// hangs off CGame, stage model jobj at _00
struct UnkGame_96BC {
	HSD_JObj* _00;    // _00
	u8 _04[0x97C];    // _04
	u32 _980;         // _980
	u8 _984[0x8CD4];  // _984
	f32 _9658;        // _9658
	f32 _965C;        // _965C
	u8 _9660[0x9794]; // _9660
	s32 _12DF4;       // _12DF4
};

// shadow offsets for the hud captions
f32 captionShadowX[4] = { -2.0f, 2.0f, 2.0f, -2.0f };
f32 captionShadowY[4] = { -2.0f, -2.0f, 2.0f, 2.0f };

u8 lbl_5_bss_0;
CStatus shotEvents;
f32 reticleSpin[10];
extern fighter::CCameraActionFighter fighterCamera;
extern MatoList matoList;
extern Fighter fighterWork;
extern PilotNwing pilotNwing;
extern FighterPanels panels;
extern s32 fireHoldFrames;
extern u8* soundCueTable[2];

extern "C" void DrawScoreHud(u32 score, u32 time, u32 gauge);
extern "C" void Fighter_Fire(Fighter* hole, s32 n);
extern "C" void Fighter_Update(Fighter* hole, u32 dt);
extern "C" void PilotNwing_Update(PilotNwing* link, u32 dt, f32 frame);
extern "C" void Fighter_Init(Fighter* hole, UnkDolObj* a, UnkDolObj* b, void* c);
// see game/cmotioncontrolcamera.h
class CMotionControlCamera {
public:
	void ChangeAction(CInterfaceCameraAction* action);
};
extern "C" void fn_8001E660(void* se, s32 id);
extern "C" void FighterPanels_Draw(FighterPanels* fade);
extern "C" void FighterPanels_Update(FighterPanels* fade, u32 dt);
// game camera
struct UnkGame_E5D38 {
	u8 _00[0xE8];  // _00
	Mtx _E8;       // _E8
	u8 _118[0x44]; // _118
	f32 _15C[7];   // _15C
	f32 _178[6];   // _178
};

extern "C" void FighterAim_Draw(FighterAim* aim, UnkGame_E5D38* cam, Mtx m);
extern "C" void ShotList_Update(ShotList* list, u32 dt);

/**
 * @note Address: stage02 .text 0x0
 * @note Size: 0xC
 */
// inline

/**
 * @note Address: stage02 .text 0xC
 * @note Size: 0x98
 */
// generated dtor

/**
 * @note Address: stage02 .text 0xA4
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0xAC
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0xB4
 * @note Size: 0xC
 */
// inline

/**
 * @note Address: stage02 .text 0xC0
 * @note Size: 0x4
 */
// inline

/**
 * @note Address: stage02 .text 0xC4
 * @note Size: 0x4
 */
// inline

/**
 * @note Address: stage02 .text 0xC8
 * @note Size: 0x4
 */
// inline

/**
 * @note Address: stage02 .text 0xCC
 * @note Size: 0x4
 */
// inline

/**
 * @note Address: stage02 .text 0xD0
 * @note Size: 0x4
 */
// inline

/**
 * @note Address: stage02 .text 0xD4
 * @note Size: 0x4
 */
// inline

/**
 * @note Address: stage02 .text 0xD8
 * @note Size: 0x38
 */
// SetEye

/**
 * @note Address: stage02 .text 0x110
 * @note Size: 0x10
 */
// inline

/**
 * @note Address: stage02 .text 0x120
 * @note Size: 0x38
 */
// SetInterest

/**
 * @note Address: stage02 .text 0x158
 * @note Size: 0x10
 */
// inline

/**
 * @note Address: stage02 .text 0x168
 * @note Size: 0x38
 */
// fn_5_168

/**
 * @note Address: stage02 .text 0x1A0
 * @note Size: 0x10
 */
// inline

/**
 * @note Address: stage02 .text 0x1B0
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0x1B8
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0x1C0
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0x1C8
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0x1D0
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0x1D8
 * @note Size: 0x16D4
 */
// draws a caption with a black shadow on every side
inline void DrawCaption(s32 id, f32 x, f32 y)
{
	s32 i;
	f32 cx;
	f32 cy;

	fn_80197E90(lbl_8025C400, 0xFF, 0xFF, 0xFF, 0xFF, x, y, 0.0f,
	            1.0f * (fn_801968BC(lbl_8025C400, GetLocalizedInterfaceText(id), 1, 20.0f) - 4.0f), 12.0f, 0.0f, 0.0f, 0.0f);
	cx = x - fn_801968BC(lbl_8025C400, GetLocalizedInterfaceText(id), 1, 20.0f) * 0.5f;
	cy = y - 13.0f;
	for (i = 0; i < 4; i++) {
		fn_80196610(lbl_8025C400, 0xFF, GetLocalizedInterfaceText(id), cx + captionShadowX[i], cy + captionShadowY[i], 0.0f, 20.0f, 20.0f);
	}
	fn_80196610(lbl_8025C400, -1, GetLocalizedInterfaceText(id), cx, cy, 0.0f, 20.0f, 20.0f);
}

extern "C" void DrawScoreHud(u32 score, u32 time, u32 gauge)
{
	CTexObj tex;
	s32 i;
	s32 d;
	f32 x;
	f32 left;
	f32 digW;
	f32 digH;
	f32 step;
	f32 w;
	u32 base;
	s32 hi;
	s32 lo;

	if (time >= 100) {
		time = 99;
	}
	if (FindStageIndexByName("stage02") == GAME_FIELD(s32, 0x3444)) {
		for (i = 0; i < 48; i++) {
			UnkDolObj* obj = (UnkDolObj*)(GAME_FIELD(u8*, 0x96F8) + i * GAME_FIELD(s32, 0x9708));
			s32 kind       = obj->_244 != NULL ? *obj->_244 : -1;
			if (kind != 0x149) {
				continue;
			}
			if (obj->_B6C == 0) {
				break;
			}

			// score
			tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x18), 0);
			w   = 1.0f * GXGetTexObjWidth(&tex);
			x   = 640.0f - w * 0.5f - 40.0f;
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
			fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, x, 40.0f, 0.0f, w, 1.0f * GXGetTexObjHeight(&tex), 0.0f, 0.0f, 0.0f);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
			{
				CTexObj unused;
				DrawCaption(0x5A, x, 40.0f);
			}
			tex  = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 8), 0);
			left = 20.0f + (x - 12.0f - 88.0f);
			digW = 0.8f * (1.0f * (GXGetTexObjWidth(&tex) / 11));
			digH = 0.8f * (1.0f * GXGetTexObjHeight(&tex));
			PSMTXScale(tex._3C._30, 0.09090909f, 1.0f, 1.0f);
			tex._38 = 1;
			base    = 255.0f;
			hi      = base | 0xFAE0CF00;
			lo      = base | 0xE9813A00;
			step    = 7.0f * digW;
			for (d = 0; d < 4; d++) {
				f32 div = 1.0f;
				s32 k;
				s32 digit;
				for (k = 0; k < d; k++) {
					div *= 10.0f;
				}
				digit = score / div;
				if (d == 0 || digit != 0) {
					PSMTXTrans(tex._3C._00, 0.09090909f * (digit % 10), 0.0f, 0.0f);
					tex._38 = 1;
					fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
					fn_80197800(lbl_8025C400, &tex, hi, hi, lo, lo, step + (left - d * digW) - 32.0f, 68.0f, 0.0f, digW, digH, 0.0f, 0.0f,
					            0.0f);
					fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				}
			}

			// time
			tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x20), 0);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
			fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 320.0f, 40.0f, 0.0f, 1.0f * GXGetTexObjWidth(&tex),
			            1.0f * GXGetTexObjHeight(&tex), 0.0f, 0.0f, 0.0f);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
			{
				CTexObj unused;
				DrawCaption(0x5B, 320.0f, 40.0f);
			}
			tex  = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 8), 0);
			digW = 1.4f * (1.0f * (GXGetTexObjWidth(&tex) / 11));
			digH = 1.4f * (1.0f * GXGetTexObjHeight(&tex));
			left = 110.0f + 11.0f;
			PSMTXScale(tex._3C._30, 0.09090909f, 1.0f, 1.0f);
			hi      = base | 0x1F33FF00;
			lo      = base | 0xFFFFFF00;
			step    = 7.0f * digW;
			tex._38 = 1;
			for (d = 0; d < 2; d++) {
				f32 div = 1.0f;
				s32 k;
				s32 digit;
				for (k = 0; k < d; k++) {
					div *= 10.0f;
				}
				digit = time / div;
				if (d == 0 || digit != 0) {
					PSMTXTrans(tex._3C._00, 0.09090909f * (digit % 10), 0.0f, 0.0f);
					tex._38 = 1;
					fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
					fn_80197800(lbl_8025C400, &tex, lo, lo, hi, hi, step + (left - d * (digW - 8.0f)) - 32.0f, 76.0f, 0.0f, digW, digH,
					            0.0f, 0.0f, 0.0f);
					fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				}
			}
			digW = 1.4f * (1.0f * (GXGetTexObjWidth(&tex) / 11));
			digH = 1.4f * (1.0f * GXGetTexObjHeight(&tex));
			left = 110.0f + 11.0f;
			PSMTXTrans(tex._3C._00, 0.90909094f, 0.0f, 0.0f);
			tex._38 = 1;
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
			fn_80197800(lbl_8025C400, &tex, lo, lo, hi, hi, 7.0f * digW + (left - (time < 10 ? 1 : 2) * (digW - 8.0f)) - 32.0f, 76.0f, 0.0f,
			            digW, digH, 0.0f, 0.0f, 0.0f);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);

			// gauge
			tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x28), 0);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
			fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, 44.0f, 0.0f, 1.0f * GXGetTexObjWidth(&tex),
			            1.0f * GXGetTexObjHeight(&tex), 0.0f, 0.0f, 0.0f);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
			{
				CTexObj unused;
				DrawCaption(0x5C, 100.0f, 44.0f);
			}
			tex  = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x30), 0);
			w    = 1.0f * GXGetTexObjWidth(&tex);
			digH = 1.0f * GXGetTexObjHeight(&tex);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
			fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, 72.0f, 0.0f, w, digH, 0.0f, 0.0f, 0.0f);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
			tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x38), 0);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
			fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f - w * 0.5f + gauge * w / 100.0f, 72.0f, 0.0f,
			            1.0f * GXGetTexObjWidth(&tex), 1.0f * GXGetTexObjHeight(&tex), 0.0f, 0.0f, 0.0f);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
			break;
		}
	}
}

// DrawScoreHud

/**
 * @note Address: stage02 .text 0x18AC
 * @note Size: 0x48
 */
// generated dtor

/**
 * @note Address: stage02 .text 0x18F4
 * @note Size: 0x244
 */
extern "C" void DrawFighterHud(void)
{
	MatoList* list;
	s32 i;
	f32 b;
	f32 a;

	if (fighterWork._00 == NULL) {
		return;
	}
	list        = &matoList;
	list->_04.x = fighterWork._F4._00.x;
	list->_04.y = fighterWork._F4._00.y;
	list->_04.z = fighterWork._F4._00.z;
	for (i = 0; i < list->_00; i++) {
		Mato* item     = &list->_2C[i];
		UnkDolObj* obj = item->_04;
		f32 w;
		f32 h;
		if (obj == NULL || !(obj->_228 & 1) || item->_19) {
			continue;
		}
		w = 0.5f * obj->vtbl->_110(obj);
		if (w < 1.0f) {
			w = 1.0f;
		}
		h = item->_04->vtbl->_114(item->_04);
		if (h < 1.0f) {
			h = 1.0f;
		}
		if (item->_04->vtbl->_118(item->_04, w, h, &a, &b, 0)) {
			Vec zero  = { 0.0f, 0.0f, 0.0f };
			item->_18 = true;
			if (a > b) {
				a = b;
			}
			item->_04->vtbl->_10C(item->_04, &zero, &item->_08, &item->_0C, &item->_10, 0);
			item->_0C -= a * 0.5f;
		} else {
			item->_18 = false;
		}
	}
	DrawScoreHud(matoList._10, matoList._1C, 100.0f * matoList._18);
	FighterAim_Draw(&fighterWork._F4, (UnkGame_E5D38*)(lbl_8025C400 + 0xE5D38), fighterWork._0C);
	FighterPanels_Draw(&panels);
}

// DrawFighterHud

/**
 * @note Address: stage02 .text 0x1B38
 * @note Size: 0x2FC
 */
extern "C" void DrawShots(void)
{
	u32 i;
	s32 j;

	if (fighterWork._00 == NULL) {
		return;
	}
	for (i = 0; i < 5; i++) {
		Shot* entry = &fighterWork._114._00[i];
		if (!entry->_00) {
			continue;
		}
		GAME_FIELD(s32, 0x29C) = 1;
		fn_8019B56C(GAME_FIELD(void*, 0x290), 1, 4, 5, 15);
		for (j = 0; j < 10; j++) {
			Vec up    = { 0.0f, 1.0f, 0.0f };
			u32 alpha = 96.0f * (1.0f - 0.1f * j);
			fn_80198258(lbl_8025C400, 16, alpha | 0xFFFFFF00, 0xFFFFFF00, entry->_38[j].x, entry->_38[j].y, entry->_38[j].z, 4.0f, 4.0f,
			            up.x, up.y, up.z);
		}
		fn_8019B56C(GAME_FIELD(void*, 0x290), 1, 2, 4, 15);
		{
			Vec up = { 0.0f, 1.0f, 0.0f };
			fn_80198258(lbl_8025C400, 16, 0xFFFFFF80, 0xFFFFFF00, entry->_1C.x, entry->_1C.y, entry->_1C.z, 4.0f, 4.0f, up.x, up.y, up.z);
		}
		{
			Vec up = { 0.0f, 1.0f, 0.0f };
			fn_80198258(lbl_8025C400, 16, 0xFFFFFF80, 0xFFFFFF00, entry->_1C.x, entry->_1C.y, entry->_1C.z, 5.0f, 5.0f, up.x, up.y, up.z);
		}
		fn_8019B56C(GAME_FIELD(void*, 0x290), 1, 4, 5, 15);
		{
			Vec up = { 0.0f, 1.0f, 0.0f };
			fn_80198258(lbl_8025C400, 16, 0x64FF64C8, 0x64FF6400, entry->_1C.x, entry->_1C.y, entry->_1C.z, 5.0f, 5.0f, up.x, up.y, up.z);
		}
		GAME_FIELD(s32, 0x29C) = 0;
	}
}

// DrawShots

/**
 * @note Address: stage02 .text 0x1E34
 * @note Size: 0x10
 */
extern "C" void fn_5_1E34(void)
{
	if (fighterWork._00 == NULL) {
		return;
	}
}

/**
 * @note Address: stage02 .text 0x1E44
 * @note Size: 0x514
 */
extern "C" void UpdateFighter(u32 arg)
{
	Mato* best;
	f32 bestDist;
	s32 i;
	void* se;

	if (fighterWork._00 == NULL) {
		return;
	}
	shotEvents.mFlags = 0;
	CPad pad(0);
	if (pad.mPad->mButton & 0x100) {
		if (pad.mPad->mTrigger & 0x100) {
			Fighter_Fire(&fighterWork, 1);
		}
		fireHoldFrames++;
	} else {
		if (fireHoldFrames >= 20) {
			Fighter_Fire(&fighterWork, 10);
		}
		fireHoldFrames = 0;
	}
	fighterWork._9C = -1.3962634f * pad.mPad->mStickX;
	Fighter_Update(&fighterWork, arg);
	PilotNwing_Update(&pilotNwing, arg, fighterWork._A0);
	matoList._14++;
	matoList._18 = fighterWork._A0 / fighterWork._A8;
	matoList._1C = fighterWork._BC / 60;
	for (i = 0; i < matoList._00; i++) {
		Mato* item = &matoList._2C[i];
		if (!item->_18) {
			item->_1C = 0;
		} else {
			if (item->_1C >= 15) {
				item->_14 = 0xFF0000C8;
			} else {
				item->_14 = 0xFFFFFF50;
			}
			item->_20 += 1.0f;
		}
	}
	se = lbl_8025C400 + 0xE7E24;
	if (fn_8001E6C8(se, 0x20006) == 0 && 0.01f < fighterWork._A0 / fighterWork._A8) {
		Vec pos;
		best                = NULL;
		fighterWork._F4._18 = NULL;
		pos                 = fighterWork._F4._00;
		PSMTXMultVec(fighterWork._0C, &pos, &pos);
		for (i = 0; i < matoList._00; i++) {
			Mato* item = &matoList._2C[i];
			f32 dist;
			f32 range;
			if (!(item->_04->_228 & 0x10000) || item->_24 <= 0) {
				continue;
			}
			{
				CVec itemPos = item->GetPos();
				dist         = PSVECDistance(&itemPos, &pos);
			}
			if (fighterWork._B4 == NULL) {
				range = 75.0f;
			} else {
				range = (s32)READ_LE32(fighterWork._B4 + 0xC) / 100.0f;
			}
			if (range >= dist && (best == NULL || dist < bestDist)) {
				best     = item;
				bestDist = dist;
			}
		}
		if (best != NULL && !best->_19) {
			if (best != NULL && fighterWork._110 != best) {
				fn_8001E904(se, 0x20006, 0xFF);
			}
			fighterWork._F4._18 = best;
		}
	}
	FighterPanels_Update(&panels, arg);
	for (i = 0; i < GET_LE32(soundCueTable[0] + i * 8); i++) {
		s32 frame = GET_LE32(soundCueTable[0] + i * 8);
		s32 id    = GET_LE32(soundCueTable[0] + i * 8 + 4);
		if (fighterWork._A4 < (f32)frame && (f32)frame <= fighterWork._A0) {
			fn_8001E904(se, id, 0xFF);
		}
	}
}

// UpdateFighter

/**
 * @note Address: stage02 .text 0x2358
 * @note Size: 0x48
 */
// generated dtor

/**
 * @note Address: stage02 .text 0x23A0
 * @note Size: 0x2C
 */
// inline

/**
 * @note Address: stage02 .text 0x23CC
 * @note Size: 0x48
 */
// generated dtor

/**
 * @note Address: stage02 .text 0x2414
 * @note Size: 0x3C
 */
extern "C" void ShowCenterPanel(bool on, s32 arg)
{
	if (on) {
		panels._04 = 1;
		panels._14 = 0;
		panels._20 = arg;
	} else {
		panels._04 = 2;
	}
}

/**
 * @note Address: stage02 .text 0x2450
 * @note Size: 0x30
 */
extern "C" void ShowLowerPanel(bool on)
{
	if (on) {
		panels._00 = 1;
		panels._10 = 0;
	} else {
		panels._00 = 2;
	}
}

/**
 * @note Address: stage02 .text 0x2480
 * @note Size: 0xA0
 */
extern "C" void InitPilotNwing(UnkDolObj* a, UnkDolObj* b, UnkDolObj* c, UnkDolObj* d)
{
	if (a == NULL || b == NULL) {
		return;
	}
	pilotNwing._00 = a;
	pilotNwing._04 = b;
	pilotNwing._08 = c;
	pilotNwing._0C = d;
	a->_228 |= 0x10000;
	pilotNwing._04->_228 &= ~0x10000ULL;
	pilotNwing._08->_228 |= 0x10000;
	pilotNwing._0C->_228 |= 0x10000;
	pilotNwing._A0 = 0.0f;
	pilotNwing._A4 = 1.0f;
}

/**
 * @note Address: stage02 .text 0x2520
 * @note Size: 0x50
 */
extern "C" s32 GetShotEvent(void)
{
	s32 ret   = 0;
	u32 flags = shotEvents.mFlags;
	if (flags & 4) {
		ret = 3;
	} else if (flags & 8) {
		ret = 4;
	} else if (flags & 1) {
		ret = 1;
	} else if (flags & 2) {
		ret = 2;
	}
	return ret;
}

/**
 * @note Address: stage02 .text 0x2570
 * @note Size: 0x448
 */
extern "C" void EndFighter(void)
{
	UnkGame_96BC* model;

	if (fighterWork._00 == NULL) {
		return;
	}
	model       = GAME_FIELD(UnkGame_96BC*, 0x96BC);
	model->_980 = 0;
	model->_980 |= 0x20000000;
	model->_980 |= 7;
	model->_12DF4 = 1;
	HSD_JObjClearMtxFlags(GAME_FIELD(UnkGame_96BC*, 0x96BC)->_00);
	((CMotionControlCamera*)(lbl_8025C400 + 0xE5D38))->ChangeAction(GAME_FIELD(CInterfaceCameraAction*, 0xE5F0C));
	if (fn_8001E6C8(lbl_8025C400 + 0xE7E24, 0x20004)) {
		fn_8001E660(lbl_8025C400 + 0xE7E24, 0x20004);
	}
	if (fighterWork._00 != NULL) {
		HSD_JObjClearMtxFlags(fighterWork._00->_00);
		if (fighterWork._08 != NULL) {
			HSD_JObjClearMtxFlags(fighterWork._08->_00);
		}
	}
	HSD_JObjClearMtxFlags(pilotNwing._00->_00);
	if (pilotNwing._08 != NULL) {
		HSD_JObjClearMtxFlags(pilotNwing._08->_00);
	}
	if (pilotNwing._0C != NULL) {
		HSD_JObjClearMtxFlags(pilotNwing._0C->_00);
	}
	fighterWork._00 = fighterWork._04 = fighterWork._08 = NULL;
	pilotNwing._00 = pilotNwing._04 = NULL;
}

// EndFighter

/**
 * @note Address: stage02 .text 0x29B8
 * @note Size: 0x2C
 */
extern "C" s32 TakeDestroyedMatoId(void)
{
	s32 ret      = matoList._28 != NULL ? matoList._28->_00 : -1;
	matoList._28 = NULL;
	return ret;
}

/**
 * @note Address: stage02 .text 0x29E4
 * @note Size: 0x10
 */
extern "C" s32 GetScore(void)
{
	return matoList._10;
}

/**
 * @note Address: stage02 .text 0x29F4
 * @note Size: 0x10
 */
extern "C" u32 GetTimeLeft(void)
{
	return matoList._1C;
}

/**
 * @note Address: stage02 .text 0x2A04
 * @note Size: 0x10
 */
extern "C" f32 GetFighterProgress(void)
{
	return matoList._18;
}

/**
 * @note Address: stage02 .text 0x2A14
 * @note Size: 0xC
 */
extern "C" void SetSoundCueTable(u8* data)
{
	soundCueTable[0] = data;
}

/**
 * @note Address: stage02 .text 0x2A20
 * @note Size: 0x1D4
 */
extern "C" void SetFighterParams(u8* data)
{
	fighterWork._B4 = data;
	fighterWork._E0 = (s32)READ_LE32(data + 0x10) / 100.0f;
	fighterWork._E4 = (s32)READ_LE32(data + 0x14) / 100.0f;
	fighterWork._E8 = (s32)READ_LE32(data + 0x18) / 100.0f;
	fighterWork._EC = (s32)READ_LE32(data + 0x1C) / 100.0f;
	fighterWork._F0 = READ_LE32(data + 0x20) * 60 + 59;
	matoList._20[0] = READ_LE32(data + 0x24);
	matoList._20[1] = READ_LE32(data + 0x28);
}

/**
 * @note Address: stage02 .text 0x2BF4
 * @note Size: 0x10
 */
extern "C" void SetSpeedRateTable(u8* rates)
{
	fighterWork._B0 = rates;
}

/**
 * @note Address: stage02 .text 0x2C04
 * @note Size: 0x108
 */
extern "C" void AddMato(UnkDolObj* obj, s32 id)
{
	MatoList* list = &matoList;
	Mato* item;
	s32 kind;

	if (list->_00 >= ARRAY_SIZE(list->_2C)) {
		return;
	}
	item      = &list->_2C[list->_00++];
	item->_04 = obj;
	item->_00 = id;
	item->_1C = 0;
	item->_19 = false;
	item->_20 = HSD_Rand();
	item->_04->_228 |= 0x10000;
	kind = item->_04->_244 != NULL ? *item->_04->_244 : -1;
	switch (kind) {
	case 0x14D:
		item->_24 = 1;
		item->_28 = 1;
		item->_2C = 0;
		break;
	case 0x2EA:
		item->_24 = 3;
		item->_28 = 3;
		item->_2C = 1;
		break;
	}
	item->_30 = &matoList;
}

// AddMato

/**
 * @note Address: stage02 .text 0x2D0C
 * @note Size: 0x1BC
 */
extern "C" void StartFighter(UnkDolObj* a, UnkDolObj* b, void* c)
{
	UnkGame_96BC* model;

	if (a == NULL || b == NULL) {
		return;
	}
	shotEvents.mFlags = 0;
	Fighter_Init(&fighterWork, a, b, c);
	matoList._00 = 0;
	matoList._10 = 0;
	matoList._14 = 0;
	matoList._18 = 0.0f;
	matoList._1C = 6000;
	matoList._28 = NULL;
	model        = GAME_FIELD(UnkGame_96BC*, 0x96BC);
	model->_980  = 0;
	model->_980 |= 0x40000000;
	model->_12DF4 = 0;
	((CMotionControlCamera*)(lbl_8025C400 + 0xE5D38))->ChangeAction(&fighterCamera);
	{
		fighterCamera.SetView(MakeVec(0.0f, 40.0f, -180.0f), MakeVec(0.0f, 0.0f, 120.0f), fighterWork._0C);
	}
	fireHoldFrames = 0;
	lbl_5_bss_0    = 0;
	panels._00     = 0;
	panels._04     = 0;
	panels._08     = 0.0f;
	panels._0C     = 0.0f;
	panels._10     = 0;
	panels._14     = 0;
	panels._18     = 6;
	panels._1C     = 6;
	panels._20     = 0;
}

// StartFighter

/**
 * @note Address: stage02 .text 0x2EC8
 * @note Size: 0x2C
 */
extern "C" void ClearFighterObjects(void)
{
	fighterWork._00 = fighterWork._04 = fighterWork._08 = NULL;
	pilotNwing._00 = pilotNwing._04 = NULL;
}

/**
 * @note Address: stage02 .text 0x2EF4
 * @note Size: 0x448
 */
extern "C" void PilotNwing_Update(PilotNwing* link, u32 dt, f32 frame)
{
	Mtx scale;
	Mtx m;
	s32 path[2] = { 0, 0 };
	HSD_JObj* jobj;

	PSMTXScale(scale, 0.5f, 0.5f, 0.5f);
	jobj = GetJointByPath(link->_04->_00, path, 2);
	PSMTXConcat(HSD_JObjGetMtxPtr(jobj), scale, link->_10);
	HSD_JObjCopyMtx(link->_00->_00, link->_10);
	link->_A0 = frame;
	link->_04->vtbl->_80(link->_04, link->_A0, 1.0f, 0.0f, 10.0f, 0, 1, 0, 0, 0);
	if (link->_08 != NULL) {
		PSMTXTrans(m, 0.0f, -1.89f, -1.0f);
		PSMTXConcat(link->_10, m, link->_40);
		HSD_JObjCopyMtx(link->_08->_00, link->_40);
	}
	if (link->_0C != NULL) {
		PSMTXTrans(m, 0.0f, -1.89f, -7.16f);
		PSMTXConcat(link->_10, m, link->_70);
		HSD_JObjCopyMtx(link->_0C->_00, link->_70);
	}
}

// PilotNwing_Update

/**
 * @note Address: stage02 .text 0x333C
 * @note Size: 0x874
 */
extern "C" void Fighter_Fire(Fighter* hole, s32 n)
{
	Mato* item = hole->_F4._18;
	Vec pos;
	Vec v;
	CVec dir;
	UnkGame_96BC* model;
	f32 dist;

	v.x = v.z = v.y = 0.0f;
	v.y             = 10.0f;
	PSMTXMultVec(hole->_0C, &v, &dir);
	if (item == NULL) {
		v = hole->_F4._00;
		PSMTXMultVec(hole->_0C, &v, &pos);
		hole->_114.Add(pos, dir, item);
	} else {
		item->_24--;
		if (item->_24 <= 0) {
			item->_19 = true;
		}
		hole->_110 = NULL;
		hole->_114.Add(item->GetPos(), dir, item);
	}
	model        = GAME_FIELD(UnkGame_96BC*, 0x96BC);
	model->_9658 = model->_9658 - n > 0.0f ? model->_9658 - n : 0.0f;
	if (model->_9658 < 0.0f) {
		model->_9658 = 0.0f;
	}
	if (model->_9658 > model->_965C) {
		model->_9658 = model->_965C;
	}
	dist = sqrtf((pos.x - dir.x) * (pos.x - dir.x) + (pos.z - dir.z) * (pos.z - dir.z));
	if (dist != 0.0f) {
		f32 angle = atan2(dir.x - pos.x, dir.z - pos.z);
		while (angle < 0.0f) {
			angle += TWO_PI;
		}
		while (TWO_PI <= angle) {
			angle -= TWO_PI;
		}
	}
	hole->_AC -= hole->_EC;
	if (hole->_AC < hole->_E0) {
		hole->_AC = hole->_E0;
	}
}

// Fighter_Fire

/**
 * @note Address: stage02 .text 0x3BB0
 * @note Size: 0x664
 */
extern "C" void Fighter_Update(Fighter* hole, u32 dt)
{
	Mtx scale;
	Mtx m;
	Mtx rot;
	Vec zero;
	s32 path[2]  = { 0, 0 };
	s32 path2[1] = { 0 };
	HSD_JObj* jobj;
	f32 rate;

	hole->_BC -= dt;
	PSMTXScale(scale, 0.5f, 0.5f, 0.5f);
	jobj = GetJointByPath(hole->_04->_00, path, 2);
	PSMTXConcat(HSD_JObjGetMtxPtr(jobj), scale, hole->_0C);
	HSD_JObjCopyMtx(hole->_00->_00, hole->_0C);
	zero.x = zero.y = zero.z = 0.0f;
	PSMTXMultVec(hole->_0C, &zero, &hole->_C8);
	PSMTXRotRad(rot, 'Y', hole->_9C);
	PSMTXTrans(m, 0.0f, -1.89f, -7.16f);
	PSMTXConcat(m, rot, m);
	jobj = GetJointByPath(hole->_00->_00, path2, 1);
	PSMTXConcat(HSD_JObjGetMtxPtr(jobj), m, hole->_3C);
	HSD_JObjCopyMtx(GAME_FIELD(UnkGame_96BC*, 0x96BC)->_00, hole->_3C);
	if (hole->_08 != NULL) {
		PSMTXTrans(m, 0.0f, 4.11f, -1.0f);
		PSMTXConcat(hole->_0C, m, hole->_6C);
		HSD_JObjCopyMtx(hole->_08->_00, hole->_6C);
	}
	hole->_AC += dt * hole->_E8 / 60.0f;
	if (hole->_E4 < hole->_AC) {
		hole->_AC = hole->_E4;
	}
	hole->_A4 = hole->_A0;
	if (hole->_B0 == NULL) {
		rate = 0.0f;
	} else {
		rate = hole->_B0[(s32)hole->_A0] / 100.0f;
		if (rate <= 0.0f) {
			rate = 1.0f;
		}
		if (2.5f < rate) {
			rate = 2.5f;
		}
	}
	hole->_A0 = hole->_AC * rate + hole->_A0;
	hole->_04->vtbl->_80(hole->_04, hole->_A0, 1.0f, 0.0f, 10.0f, 0, 1, 0, 0, 0);
	ShotList_Update(&hole->_114, dt);
}

// Fighter_Update

/**
 * @note Address: stage02 .text 0x4214
 * @note Size: 0x2DC
 */
extern "C" void Fighter_Init(Fighter* hole, UnkDolObj* a, UnkDolObj* b, void* c)
{
	HSD_JObj* jobj;
	void* aobj;
	f32 x;
	f32 y;
	f32 z;
	u32 i;

	hole->_00 = a;
	hole->_04 = b;
	hole->_08 = (UnkDolObj*)c;
	hole->_00->_228 |= 0x10000;
	hole->_00->_228 |= 0x40000;
	hole->_04->_228 &= ~0x10000ULL;
	hole->_A0 = 0.0f;
	jobj      = hole->_04->_00;
	if (jobj == NULL) {
		aobj = NULL;
	} else if ((aobj = fn_801908F8(jobj)) == NULL && (aobj = fn_801905D4(jobj)) == NULL && (aobj = fn_801902C4(jobj)) == NULL) {
		aobj = NULL;
	}
	hole->_A8       = aobj != NULL ? HSD_AObjGetEndFrame(aobj) : 0.0f;
	hole->_AC       = 1.0f;
	hole->_B8       = 0;
	hole->_BC       = hole->_F0;
	z               = hole->_B4 == NULL ? 170.0f : (s32)READ_LE32(hole->_B4 + 8) / 100.0f;
	y               = hole->_B4 == NULL ? 20.0f : (s32)READ_LE32(hole->_B4 + 4) / 100.0f;
	x               = hole->_B4 == NULL ? 0.0f : (s32)READ_LE32(hole->_B4) / 100.0f;
	hole->_F4._00.x = x;
	hole->_F4._00.y = y;
	hole->_F4._00.z = z;
	hole->_F4._18   = NULL;
	hole->_110      = NULL;
	for (i = 0; i < 5; i++) {
		hole->_114._00[i]._00        = false;
		hole->_114._00[i]._B4.mFlags = 0;
	}
	hole->_114._3AC = hole->_114._3B0 = 0;
}

// Fighter_Init

/**
 * @note Address: stage02 .text 0x44F0
 * @note Size: 0xCB4
 */
extern "C" void FighterPanels_Draw(FighterPanels* fade)
{
	CTexObj tex;
	s32 i;

	if (FindStageIndexByName("stage02") == GAME_FIELD(s32, 0x3444)) {
		for (i = 0; i < 48; i++) {
			UnkDolObj* obj = (UnkDolObj*)(GAME_FIELD(u8*, 0x96F8) + i * GAME_FIELD(s32, 0x9708));
			s32 kind       = obj->_244 != NULL ? *obj->_244 : -1;
			f32 y;
			f32 half;
			f32 w;
			f32 h;
			if (kind != 0x149 || obj->_B6C == 0) {
				continue;
			}
			if (fade->_08 > 0.0f) {
				tex  = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x50), 0);
				w    = 1.1f * (1.0f * GXGetTexObjWidth(&tex));
				y    = 320.0f - 32.0f;
				half = fade->_08 * (1.0f * GXGetTexObjHeight(&tex));
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, y, 0.0f, w, half, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + (fade->_10 + 25) * 8), 0);
				w   = 1.1f * (1.0f * GXGetTexObjWidth(&tex));
				h   = fade->_08 * (1.0f * GXGetTexObjHeight(&tex));
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, y, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x58), 0);
				half *= 0.5f;
				w = 1.1f * (1.0f * GXGetTexObjWidth(&tex));
				h = 1.0f * GXGetTexObjHeight(&tex);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, y - half, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, y + half, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
			}
			if (fade->_0C > 0.0f) {
				u16 texW;
				tex  = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x40), 0);
				texW = GXGetTexObjWidth(&tex);
				half = fade->_0C * (1.0f * GXGetTexObjHeight(&tex));
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, 180.0f, 0.0f, 1.1f * (1.0f * texW), half, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				if (fade->_20 == 0) {
					tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + (fade->_14 + 12) * 8), 0);
				} else {
					tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + (fade->_14 + 18) * 8), 0);
				}
				w = 1.1f * (1.0f * GXGetTexObjWidth(&tex));
				h = fade->_0C * (1.0f * GXGetTexObjHeight(&tex));
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, 180.0f, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				tex = ((CTexObj*)(obj->_A6C))->Init((TPLDescriptor*)(obj->_A4C[2] + 0x48), 0);
				half *= 0.5f;
				w = 1.1f * (1.0f * GXGetTexObjWidth(&tex));
				h = 1.0f * GXGetTexObjHeight(&tex);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, 180.0f - half, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
				fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, 100.0f, 180.0f + half, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
				fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
			}
		}
	}
}

// FighterPanels_Draw

/**
 * @note Address: stage02 .text 0x51A4
 * @note Size: 0x240
 */
extern "C" void FighterPanels_Update(FighterPanels* fade, u32 dt)
{
	switch (fade->_00) {
	case 0:
		break;
	case 1:
		fade->_08 += 0.06f * dt;
		if (fade->_08 > 1.0f) {
			fade->_08 = 1.0f;
			fade->_00 = 0;
		}
		break;
	case 2:
		fade->_08 -= 0.06f * dt;
		if (fade->_08 < 0.0f) {
			fade->_08 = 0.0f;
			fade->_00 = 0;
		}
		break;
	}
	fade->_18 -= dt;
	if (--fade->_18 < 0) {
		fade->_10++;
		if (fade->_10 > 8) {
			fade->_10 = 0;
		}
		fade->_18 = 6;
	}
	switch (fade->_04) {
	case 0:
		break;
	case 1:
		fade->_0C += 0.06f * dt;
		if (fade->_0C > 1.0f) {
			fade->_0C = 1.0f;
			fade->_04 = 0;
		}
		break;
	case 2:
		fade->_0C -= 0.06f * dt;
		if (fade->_0C < 0.0f) {
			fade->_0C = 0.0f;
			fade->_04 = 0;
		}
		break;
	}
	fade->_1C -= dt;
	if (--fade->_1C < 0) {
		fade->_14++;
		if (fade->_14 >= (fade->_20 == 0 ? 6 : 7)) {
			fade->_14 = 0;
		}
		fade->_1C = 6;
	}
}

/**
 * @note Address: stage02 .text 0x53E4
 * @note Size: 0x664
 */
extern "C" void FighterAim_Draw(FighterAim* aim, UnkGame_E5D38* cam, Mtx m)
{
	Vec pos;
	CTexObj tex;
	Vec ring[65];
	f32 cx;
	f32 cy;
	s32 k;
	s32 i;
	s32 j;

	if (fn_8001E6C8(lbl_8025C400 + 0xE7E24, 0x20006) == 0 && aim->_18 == NULL) {
		return;
	}
	PSMTXMultVec(m, &aim->_00, &pos);
	GXProject(pos.x, pos.y, pos.z, cam->_E8, cam->_15C, cam->_178, &aim->_0C, &aim->_10, &aim->_14);
	if (aim->_18 == NULL) {
		cx = aim->_0C;
		cy = aim->_10;
	} else {
		cx = aim->_18->_08;
		cy = aim->_18->_0C;
	}
	fn_8019B56C(GAME_FIELD(void*, 0x290), 1, 4, 5, 15);
	fn_8019B34C(GAME_FIELD(void*, 0x290), 12, 5);
	for (i = 9; i > 0; i--) {
		reticleSpin[i] = reticleSpin[i - 1];
	}
	reticleSpin[0] = 0.0f;
	for (k = 0; k < 2; k++) {
		f32 radius = k == 0 ? 10.0f : 30.000002f;
		f32 inner;
		s32 color;
		for (i = 0; i < 65; i++) {
			f32 angle = 0.09817477f * i;
			ring[i].x = sin(angle) * radius + cx;
			ring[i].y = cos(angle) * radius + cy;
			ring[i].z = 0.0f;
		}
		fn_801990EC(lbl_8025C400, ring, -1, 65);
		inner = radius - 10.0f;
		color = -1;
		for (j = 0; j < 10; j++) {
			for (i = 0; i < 5; i++) {
				f32 angle = HALF_PI * i;
				f32 s     = sin(angle + reticleSpin[j]);
				f32 c     = cos(angle + reticleSpin[j]);
				fn_801992BC(lbl_8025C400, 0, color, color, s * radius + cx, c * radius + cy, 0.0f, s * inner + cx, c * inner + cy, 0.0f);
			}
			color = (color & ~0xFF) | (u8)(s32)(0.5f * (255.0f * (10 - j) / 10.0f));
		}
	}
	{
		static s32 frame = 0;
		frame++;
		for (i = 0; i < 4; i++) {
			f32 angle = HALF_PI * i;
			f32 dist  = 30.000002f + 3.0f * sin(DEG2RAD * ((frame * 24) % 360));
			f32 s     = sin(angle);
			f32 c     = cos(angle);
			u16 w;
			u16 h;
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 0);
			tex = ((CTexObj*)(lbl_8025C400 + 0x3D6C))->Init((TPLDescriptor*)(GAME_FIELD(u32*, 0x3D4C)[2] + 0x400), 0);
			w   = GXGetTexObjWidth(&tex);
			h   = GXGetTexObjHeight(&tex);
			fn_80197800(lbl_8025C400, &tex, -1, -1, -1, -1, dist * s + cx, dist * c + cy, 0.0f, 1.1f * w, h, 0.0f, 0.0f, angle);
			fn_8019AFA0(GAME_FIELD(void*, 0x294), 4);
		}
	}
}

// FighterAim_Draw

// after FighterAim_Draw so its static frame counter lands between reticleSpin and these in .bss
fighter::CCameraActionFighter fighterCamera;
MatoList matoList;
Fighter fighterWork;
PilotNwing pilotNwing;
FighterPanels panels;
s32 fireHoldFrames;
u8* soundCueTable[2];

/**
 * @note Address: stage02 .text 0x5A48
 * @note Size: 0x2A0
 */
extern "C" void ShotList_Update(ShotList* list, u32 dt)
{
	u32 i;
	s32 j;

	for (i = 0; i < 5; i++) {
		Shot* entry = &list->_00[i];
		if (!entry->_00) {
			continue;
		}
		if (entry->_00) {
			entry->_34 -= dt;
			if (entry->_34 <= 0) {
				Mato* item;
				entry->_00 = false;
				item       = entry->_B0;
				if (item != NULL) {
					if (--item->_28 > 0) {
						item->_19 = false;
					} else if (item->_04 != NULL && (item->_04->_228 & 0x10000)) {
						item->_30->_28 = item;
						item->_30->_10 += item->_30->_20[item->_2C];
						shotEvents.mFlags |= 1;
					}
					entry->_B4.mFlags |= 1;
				} else {
					entry->_B4.mFlags |= 2;
				}
			} else {
				entry->_1C.x = entry->_28.x * dt + entry->_1C.x;
				entry->_1C.y = entry->_28.y * dt + entry->_1C.y;
				entry->_1C.z = entry->_28.z * dt + entry->_1C.z;
				for (j = 9; j > 0; j--) {
					entry->_38[j] = entry->_38[j - 1];
				}
				entry->_38[0] = entry->_1C;
			}
		}
		if (entry->_B4.mFlags & 1) {
			list->_3AC++;
			list->_3B0 = 0;
			if (list->_3AC >= 5) {
				shotEvents.mFlags |= 4;
				list->_3AC = 0;
			}
		} else if (entry->_B4.mFlags & 2) {
			list->_3AC = 0;
			list->_3B0++;
			if (list->_3B0 >= 5) {
				shotEvents.mFlags |= 8;
				list->_3B0 = 0;
			}
		}
		entry->_B4.mFlags = 0;
	}
}

// ShotList_Update

/**
 * @note Address: stage02 .text 0x5CE8
 * @note Size: 0x170
 */
void fighter::CCameraActionFighter::Update(u32)
{
	Vec v;

	if (mTargetMtx == NULL) {
		return;
	}
	CPad pad(0);
	if (pad.mPad->mTrigger & 0x800) {
		if (mCenterView) {
			mCenterView = false;
		} else {
			mCenterView = true;
		}
	}
	SetFov(40.0f);
	if (mCenterView) {
		v.x = v.y = v.z = 0.0f;
		v.z             = 80.0f;
		PSMTXMultVec(mTargetMtx, &v, &v);
		SetInterest(&v);
		v.x = v.z = 0.0f;
		SetEye(&v);
	} else {
		PSMTXMultVec(mTargetMtx, &mEyeOffset, &v);
		SetEye(&v);
		PSMTXMultVec(mTargetMtx, &mInterestOffset, &v);
		SetInterest(&v);
	}
}

/**
 * @note Address: stage02 .text 0x5E58
 * @note Size: 0x88
 */
// generated dtor

/**
 * @note Address: stage02 .text 0x5EE0
 * @note Size: 0x4
 */
// inline

/**
 * @note Address: stage02 .text 0x5EE4
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0x5EEC
 * @note Size: 0x8
 */
// inline

/**
 * @note Address: stage02 .text 0x5EF4
 * @note Size: 0xC
 */
// inline

/**
 * @note Address: stage02 .text 0x5F00
 * @note Size: 0x134
 */
// fn_5_5F00

/**
 * @note Address: stage02 .text 0x6034
 * @note Size: 0x6C
 */
// generated dtor

/**
 * @note Address: stage02 .text 0x60A0
 * @note Size: 0x54
 */
// generated dtor

/**
 * @note Address: stage02 .text 0x60F4
 * @note Size: 0x18
 */
// inline ctor

/**
 * @note Address: stage02 .text 0x610C
 * @note Size: 0x1C
 */
// inline ctor

/**
 * @note Address: stage02 .text 0x6128
 * @note Size: 0x48
 */
// generated dtor
