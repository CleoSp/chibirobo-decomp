#include "game/hsd_jobj.h"
#include "game/gmath.h"
#include "Version.h"

extern "C" {
f64 sin(f64 x);
s32 HSD_Randi(s32 max);
void PSMTXScale(Mtx m, f32 x, f32 y, f32 z);
void PSMTXTrans(Mtx m, f32 x, f32 y, f32 z);
}

struct _GXTexObj {
	u32 dummy[8];
};

extern "C" u16 GXGetTexObjWidth(_GXTexObj* obj);
extern "C" u16 GXGetTexObjHeight(_GXTexObj* obj);

struct UnkPair {
	u32 _00; // _00
	u32 _04; // _04
};

struct TPLDescriptor;

class CTexObj : public _GXTexObj {
public:
	u32 _20;     // _20
	u32 _24;     // _24
	UnkPair _28; // _28
	u32 _30;     // _30
	u32 _34;     // _34
	s32 _38;     // _38
	Mtx mMtx[4]; // _3C
	// _FC vtable

	CTexObj() { }
	virtual ~CTexObj() { }

	CTexObj& Init(TPLDescriptor* desc, u32 tlutName);
};

// vtable is in the dol
class CFile {
public:
	u8 _00[0xC0]; // _00
	s32 _C0;      // _C0
	u8 _C4[0x8];  // _C4
	u8* mData;    // _CC
	u32 _D0;      // _D0
	u32 _D4;      // _D4
	u8 _D8[0xC];  // _D8
	u32 _E4;      // _E4
	// _E8 vtable

	CFile()
	{
		_C0   = -1;
		_D4   = 0;
		mData = NULL;
		_D0   = 0;
		_E4   = 1;
	}
	~CFile() { }
	virtual void vf08();                                         // _08
	virtual void vf0C();                                         // _0C
	virtual void vf10();                                         // _10
	virtual void vf14();                                         // _14
	virtual void vf18();                                         // _18
	virtual void vf1C();                                         // _1C
	virtual void vf20();                                         // _20
	virtual BOOL ReadEx(const char* path, u32 offset, u32 size); // _24

	void Release() { vf20(); }
};

class CTpl : public CFile {
public:
	CTexObj mTex; // _EC
	u32 _1EC;     // _1EC

	CTpl() { }
	~CTpl() { _1EC = 0; }
	virtual void vf18(); // _18
	virtual void vf20(); // _20
};

struct UnkObj {
#if defined(VERSION_GGTJ01_01)
	u8 _00[0x220]; // _00
#else
	u8 _00[0x228]; // _00
#endif
	u64 mFlags; // _228, JP _220
};
#if defined(VERSION_GGTJ01_01)
typedef char UnkObj_size_check[sizeof(UnkObj) == 0x228 ? 1 : -1];
#else
typedef char UnkObj_size_check[sizeof(UnkObj) == 0x230 ? 1 : -1];
#endif

struct UnkObjTable {
	void* mList; // _00
};

// partial MainGame layout
struct CGameS03View {
	u8 _00000[0x290]; // _00000
	void* _290;       // _00290
	void* _294;       // _00294
#if defined(VERSION_GGTJ01_01)
	u8 _00298[0x19A0 - 0x298]; // _00298
#elif defined(VERSION_GGTP01)
	u8 _00298[0x19BC - 0x298]; // _00298
#else
	u8 _00298[0x19B8 - 0x298]; // _00298
#endif
	u32 mPadHeld;               // _019B8, JP _019A0, PAL _019BC
	u8 _019BC[0xC];             // _019BC, JP _019A4, PAL _019C0
	u32 mPadTrig;               // _019C8, JP _019B0, PAL _019CC
	u8 _019CC[0x8];             // _019CC, JP _019B4, PAL _019D0
	u32 mPadRepeat;             // _019D4, JP _019BC, PAL _019D8
	u8 _019D8[0x1B10 - 0x19D8]; // _019D8, JP _019C0, PAL _019DC
	u64 mFlags;                 // _01B10, JP _01AF8, PAL _01B18
#if defined(VERSION_GGTJ01_01)
	u8 _01B18[0x5D038 - 0x1B00]; // _01B00
#elif defined(VERSION_GGTP01)
	u8 _01B18[0x5D080 - 0x1B20]; // _01B20
#else
	u8 _01B18[0x5D080 - 0x1B18]; // _01B18
#endif
	UnkObjTable mObjTable; // _5D080, JP _5D038
#if defined(VERSION_GGTJ01_01)
	u8 _5D084[0xE7114 - 0x5D03C]; // _5D03C
#else
	u8 _5D084[0xE7DFC - 0x5D084]; // _5D084
#endif
	void* _E7DFC;    // _E7DFC, JP _E7114
	u8 _E7E00[0x24]; // _E7E00, JP _E7118
	u8 mSound[4];    // _E7E24, JP _E713C
};
#if defined(VERSION_GGTJ01_01)
typedef char CGameS03View_size_check[sizeof(CGameS03View) == 0xE7140 ? 1 : -1];
#else
typedef char CGameS03View_size_check[sizeof(CGameS03View) == 0xE7E28 ? 1 : -1];
#endif

extern "C" CGameS03View lbl_8025C400;

extern "C" {
UnkObj* fn_8007F570(UnkObjTable* mgr, s16 id);
BOOL fn_8001E6C8(void* sound, s32 id);
void fn_8001E904(void* sound, s32 id, s32 vol);
void fn_801EA1A4(s32 x);
void fn_801468FC(void* p);
void fn_801469A8(void* p, s32 id);
void fn_8019B56C(void* p, s32, s32, s32, s32);
void fn_8019AFA0(void* p, s32);
void fn_80197800(CGameS03View* game, CTexObj* tex, u32 c0, u32 c1, u32 c2, u32 c3, f32 x, f32 y, f32 z, f32 w, f32 h, f32, f32, f32);
}

struct DecaPanelKey {
	f32 x;    // _00
	f32 y;    // _04
	u8 mChar; // _08
};

struct DecaPanelKeySprite {
	s32 mTex;   // _00
	f32 mScale; // _04
	f32 mTrans; // _08
	s32 mKey;   // _0C
	f32 mW;     // _10
	f32 mH;     // _14
};

class DecaPanel {
public:
	u32 mState;       // _000
	CTpl mTpl;        // _004
	s32 mActive;      // _1F4
	f32 mFade;        // _1F8
	CTexObj mTexs[5]; // _1FC
	u8 mDigits[6];    // _6FC
	u8 mDigitNum;     // _702
	s32 mCode;        // _704
	s8 mCursorX;      // _708
	s8 mCursorY;      // _709
	s8 mLocked;       // _70A
	f32 mCurX;        // _70C
	f32 mCurY;        // _710
	f32 mTargetX;     // _714
	f32 mTargetY;     // _718

	void ResetInput();
	void LoadTextures();
};

struct SavedObjFlag {
	s32 mId;   // _00
	u8 mFlags; // _04
};

struct SavedObjFlagList {
	void Clear();
	void Apply(s32 mode);

	SavedObjFlag mEntries[300]; // _000
	s32 mNum;                   // _960
};

extern "C" {
s32 CmdGetDecaPassword(s32 cmd, s32 argc, s32* args);
s32 CmdIsDecaPanelOpen(s32 cmd, s32 argc, s32* args);
s32 CmdCloseDecaPanel(s32 cmd, s32 argc, s32* args);
s32 CmdOpenDecaPanel(s32 cmd, s32 argc, s32* args);
s32 CmdApplySavedObjFlags(s32 cmd, s32 argc, s32* args);
s32 CmdSaveObjFlag(s32 cmd, s32 argc, s32* args);
s32 CmdClearSavedObjFlags(s32 cmd, s32 argc, s32* args);
s32 CmdClearObjFlagList(s32 cmd, s32 argc, s32* args);
s32 CmdAddObjFlagList(s32 cmd, s32 argc, s32* args);
s32 CmdNop(s32 cmd, s32 argc, s32* args);
void ExitStage(void* arg);
void DrawStageHud(void* arg);
void UpdateStage(s32 frames);
void InitStage(void* arg);
void DecaPanel_Update(DecaPanel* work);
}

typedef void (*RelSlotFunc)(void* arg);
typedef s32 (*RelCmdFunc)(s32 cmd, s32 argc, s32* args);

extern "C" {
RelSlotFunc _prolog_slots[7] = { InitStage, (RelSlotFunc)UpdateStage, NULL, NULL, DrawStageHud, NULL, ExitStage };
RelCmdFunc _prolog_cmds[]
    = { CmdAddObjFlagList, CmdClearObjFlagList, CmdClearSavedObjFlags, CmdSaveObjFlag,    CmdApplySavedObjFlags, CmdNop, CmdNop,
	    CmdOpenDecaPanel,  CmdCloseDecaPanel,   CmdIsDecaPanelOpen,    CmdGetDecaPassword };
}

// 4 rows of 3 keys
static DecaPanelKey decaPanelKeys[12] = {
	{ -58.0f, -40.0f, '7' }, { -1.0f, -40.0f, '8' },  { 56.0f, -40.0f, '9' },  { -58.0f, 17.0f, '4' },
	{ -1.0f, 17.0f, '5' },   { 56.0f, 17.0f, '6' },   { -58.0f, 74.0f, '1' },  { -1.0f, 74.0f, '2' },
	{ 56.0f, 74.0f, '3' },   { -29.0f, 131.0f, 'C' }, { -29.0f, 131.0f, 'C' }, { 56.0f, 131.0f, '0' },
};

static s32 decaPanelKeySounds[12] = {
	0x5000E, 0x5000F, 0x50010, 0x5000B, 0x5000C, 0x5000D, 0x50008, 0x50009, 0x5000A, 0x50012, 0x50012, 0x50011,
};

static f32 decaPanelDigitPos[6][2] = {
	{ -68.0f, -115.0f }, { -41.0f, -115.0f }, { -14.0f, -115.0f }, { 13.0f, -115.0f }, { 40.0f, -115.0f }, { 67.0f, -115.0f },
};

// which cell of the digit strip each of '0' to '9' uses
static s32 decaPanelDigitCells[10] = { 9, 0, 1, 2, 3, 4, 5, 6, 7, 8 };

static DecaPanel decaPanel;
static SavedObjFlagList savedObjFlags;

inline void DecaPanel::ResetInput()
{
	mDigits[0] = ' ';
	mDigits[1] = ' ';
	mDigits[2] = ' ';
	mDigits[3] = ' ';
	mDigits[4] = ' ';
	mDigits[5] = ' ';
	mDigitNum  = 0;
	mCode      = 0;
	mCursorX   = 0;
	mCursorY   = 3;
	mLocked    = 0;
	mCurX = mTargetX = decaPanelKeys[mCursorX + mCursorY * 3].x;
	mCurY = mTargetY = decaPanelKeys[mCursorX + mCursorY * 3].y;
}

inline UnkObj* GetObjById(s16 id)
{
	if (lbl_8025C400.mObjTable.mList != NULL) {
		return fn_8007F570(&lbl_8025C400.mObjTable, id);
	}
	return NULL;
}

inline u32 FadeColor(f32 fade)
{
	return (u32)(255.0f * fade) | 0xFFFFFF00;
}

// todo: cleanup
/**
 * @note Address: N/A
 * @note Size: ?
 */
inline void DecaPanel::LoadTextures()
{
	s32 i;

	switch (mState) {
	case 1:
		if (mTpl.ReadEx("tpl/stage03.tpl", 0, 0)) {
			for (i = 0; i < 5; i++) {
				mTexs[i] = mTpl.mTex.Init((TPLDescriptor*)(*(u8**)(mTpl.mData + 8) + i * 8), 0);
			}
			mState  = 2;
			mActive = 0;
			mFade   = 0.0f;
		}
		break;
	case 2:
		break;
	}
}

// todo: cleanup
/**
 * @note Address: N/A
 * @note Size: ?
 */
inline void SavedObjFlagList::Clear()
{
	int i;
	mNum = 0;
	for (i = 0; i < 300; i++) {
		mEntries[i].mId    = -1;
		mEntries[i].mFlags = 0;
	}
}

// todo: cleanup
/**
 * @note Address: N/A
 * @note Size: ?
 */
inline void SavedObjFlagList::Apply(s32 mode)
{
	s32 i;

	if (mode != 0) {
		if (mNum <= 0) {
			return;
		}
		for (i = 0; i < mNum; i++) {
			if (mEntries[i].mId == -1) {
				break;
			}
			UnkObj* obj = GetObjById(mEntries[i].mId);
			if (mEntries[i].mFlags & 1) {
				obj->mFlags |= 0x10000ULL;
			}
		}
	} else {
		if (mNum <= 0) {
			return;
		}
		for (i = 0; i < mNum; i++) {
			if (mEntries[i].mId == -1) {
				break;
			}
			UnkObj* obj = GetObjById(mEntries[i].mId);
			obj->mFlags &= ~0x10000ULL;
		}
	}
}

/**
 * @note Address: stage03 .text 0x0
 * @note Size: 0x10
 */
extern "C" s32 CmdGetDecaPassword(s32 cmd, s32 argc, s32* args)
{
	return decaPanel.mCode;
}

/**
 * @note Address: stage03 .text 0x10
 * @note Size: 0x10
 */
extern "C" s32 CmdIsDecaPanelOpen(s32 cmd, s32 argc, s32* args)
{
	return decaPanel.mActive;
}

/**
 * @note Address: stage03 .text 0x20
 * @note Size: 0x40
 */
extern "C" s32 CmdCloseDecaPanel(s32 cmd, s32 argc, s32* args)
{
	decaPanel.mActive = 0;
	lbl_8025C400.mFlags &= ~2ULL;
	return 0;
}

/**
 * @note Address: stage03 .text 0x60
 * @note Size: 0x94
 */
extern "C" s32 CmdOpenDecaPanel(s32 cmd, s32 argc, s32* args)
{
	decaPanel.ResetInput();
	decaPanel.mActive = 1;
	lbl_8025C400.mFlags |= 2ULL;
	return 0;
}

// CmdOpenDecaPanel

/**
 * @note Address: stage03 .text 0xF4
 * @note Size: 0xBC8
 */
extern "C" void DecaPanel_Update(DecaPanel* work)
{
	if (work->mState != 2) {
		return;
	}

	if (work->mActive) {
		if (work->mFade < 1.0f && (work->mFade += 1.0f / 6.0f) > 1.0f) {
			work->mFade = 1.0f;
		}
	} else if (work->mFade > 0.0f && (work->mFade -= 1.0f / 6.0f) < 0.0f) {
		work->mFade = 0.0f;
	}

	if (work->mFade >= 1.0f) {
		u8 cur = decaPanelKeys[work->mCursorX + work->mCursorY * 3].mChar;
		if (lbl_8025C400.mPadHeld & 0x100) {
			work->mLocked = 1;
		} else {
			work->mLocked = 0;
			if (lbl_8025C400.mPadRepeat & 1) {
				do {
					if (--work->mCursorX < 0) {
						work->mCursorX = 2;
					}
				} while (cur == decaPanelKeys[work->mCursorX + work->mCursorY * 3].mChar);
			} else if (lbl_8025C400.mPadRepeat & 2) {
				do {
					if (++work->mCursorX > 2) {
						work->mCursorX = 0;
					}
				} while (cur == decaPanelKeys[work->mCursorX + work->mCursorY * 3].mChar);
			}
			if (lbl_8025C400.mPadRepeat & 8) {
				do {
					if (--work->mCursorY < 0) {
						work->mCursorY = 3;
					}
				} while (cur == decaPanelKeys[work->mCursorX + work->mCursorY * 3].mChar);
			} else if (lbl_8025C400.mPadRepeat & 4) {
				do {
					if (++work->mCursorY > 3) {
						work->mCursorY = 0;
					}
				} while (cur == decaPanelKeys[work->mCursorX + work->mCursorY * 3].mChar);
			}
		}

		if (lbl_8025C400.mPadTrig & 0x100) {
			u8 ch = decaPanelKeys[work->mCursorX + work->mCursorY * 3].mChar;
			fn_8001E904(lbl_8025C400.mSound, decaPanelKeySounds[work->mCursorX + work->mCursorY * 3], 0xFF);
			if (ch == 'C') {
				work->mDigits[0] = ' ';
				work->mDigits[1] = ' ';
				work->mDigits[2] = ' ';
				work->mDigits[3] = ' ';
				work->mDigits[4] = ' ';
				work->mDigits[5] = ' ';
				work->mDigitNum  = 0;
				work->mCode      = 0;
			} else {
				if (work->mDigitNum < 6) {
					if (work->mDigitNum != 0) {
						work->mDigits[0] = work->mDigits[1];
						work->mDigits[1] = work->mDigits[2];
						work->mDigits[2] = work->mDigits[3];
						work->mDigits[3] = work->mDigits[4];
						work->mDigits[4] = work->mDigits[5];
					}
					work->mDigits[5] = ch;
					work->mDigitNum++;
				}
				if (work->mDigitNum >= 6) {
					work->mCode = 0;
					if (work->mDigits[0] != ' ') {
						work->mCode = work->mCode * 10 + work->mDigits[0] - '0';
					}
					if (work->mDigits[1] != ' ') {
						work->mCode = work->mCode * 10 + work->mDigits[1] - '0';
					}
					if (work->mDigits[2] != ' ') {
						work->mCode = work->mCode * 10 + work->mDigits[2] - '0';
					}
					if (work->mDigits[3] != ' ') {
						work->mCode = work->mCode * 10 + work->mDigits[3] - '0';
					}
					if (work->mDigits[4] != ' ') {
						work->mCode = work->mCode * 10 + work->mDigits[4] - '0';
					}
					if (work->mDigits[5] != ' ') {
						work->mCode = work->mCode * 10 + work->mDigits[5] - '0';
					}
					work->mActive = 0;
					lbl_8025C400.mFlags &= ~2ULL;
				}
			}
		}
		if (lbl_8025C400.mPadTrig & 0x200) {
			work->mCode   = -1;
			work->mActive = 0;
			lbl_8025C400.mFlags &= ~2ULL;
		}
	}

	if (work->mFade > 0.0f) {
		DecaPanelKey* key;
		CTexObj* tex;
		f32 keyW, keyH, wideW, wideH;
		s32 i;

		fn_8019B56C(lbl_8025C400._290, 1, 4, 5, 15);
		fn_8019AFA0(lbl_8025C400._294, 0);

		key            = &decaPanelKeys[work->mCursorX + work->mCursorY * 3];
		work->mTargetX = key->x;
		work->mTargetY = key->y;
		work->mCurX += 0.8f * (work->mTargetX - work->mCurX);
		work->mCurY += 0.8f * (work->mTargetY - work->mCurY);

		tex = &work->mTexs[0];
		{
			u16 w     = GXGetTexObjWidth(tex);
			u16 h     = GXGetTexObjHeight(tex);
			u32 color = FadeColor(work->mFade);
			fn_80197800(&lbl_8025C400, tex, color, color, color, color, 320.0f, 200.0f, 0.0f, 0.9f * w, 0.9f * h, 0.0f, 0.0f, 0.0f);
		}

		keyW  = 0.9f * (GXGetTexObjWidth(&work->mTexs[1]) / 10);
		keyH  = 0.9f * GXGetTexObjHeight(&work->mTexs[1]);
		wideW = 0.9f * GXGetTexObjWidth(&work->mTexs[2]);
		wideH = 0.9f * GXGetTexObjHeight(&work->mTexs[2]);

		DecaPanelKeySprite draws[12] = {
			{ 1, 0.1f, 0.6f, 0, 0.0f, 0.0f }, { 1, 0.1f, 0.7f, 1, 0.0f, 0.0f },  { 1, 0.1f, 0.8f, 2, 0.0f, 0.0f },
			{ 1, 0.1f, 0.3f, 3, 0.0f, 0.0f }, { 1, 0.1f, 0.4f, 4, 0.0f, 0.0f },  { 1, 0.1f, 0.5f, 5, 0.0f, 0.0f },
			{ 1, 0.1f, 0.0f, 6, 0.0f, 0.0f }, { 1, 0.1f, 0.1f, 7, 0.0f, 0.0f },  { 1, 0.1f, 0.2f, 8, 0.0f, 0.0f },
			{ 2, 1.0f, 0.0f, 9, 0.0f, 0.0f }, { 2, 1.0f, 0.0f, 10, 0.0f, 0.0f }, { 1, 0.1f, 0.9f, 11, 0.0f, 0.0f },
		};
		draws[0].mW  = keyW;
		draws[0].mH  = keyH;
		draws[1].mW  = keyW;
		draws[1].mH  = keyH;
		draws[2].mW  = keyW;
		draws[2].mH  = keyH;
		draws[3].mW  = keyW;
		draws[3].mH  = keyH;
		draws[4].mW  = keyW;
		draws[4].mH  = keyH;
		draws[5].mW  = keyW;
		draws[5].mH  = keyH;
		draws[6].mW  = keyW;
		draws[6].mH  = keyH;
		draws[7].mW  = keyW;
		draws[7].mH  = keyH;
		draws[8].mW  = keyW;
		draws[8].mH  = keyH;
		draws[9].mW  = wideW;
		draws[9].mH  = wideH;
		draws[10].mW = wideW;
		draws[10].mH = wideH;
		draws[11].mW = keyW;
		draws[11].mH = keyH;

		for (i = 0; i < 12; i++) {
			if (work->mLocked && key->mChar == decaPanelKeys[i].mChar) {
				continue;
			}
			tex = &work->mTexs[draws[i].mTex];
			PSMTXScale(tex->mMtx[1], draws[i].mScale, 1.0f, 1.0f);
			tex->_38 = 1;
			PSMTXTrans(tex->mMtx[0], draws[i].mTrans, 0.0f, 0.0f);
			tex->_38          = 1;
			DecaPanelKey* pos = &decaPanelKeys[draws[i].mKey];
			f32 x             = 0.9f * pos->x;
			u32 color         = FadeColor(work->mFade);
			fn_80197800(&lbl_8025C400, tex, color, color, color, color, 320.0f + x, 200.0f + 0.9f * pos->y, 0.0f, draws[i].mW, draws[i].mH,
			            0.0f, 0.0f, 0.0f);
		}

		tex = &work->mTexs[4];
		PSMTXScale(tex->mMtx[1], 0.1f, 1.0f, 1.0f);
		tex->_38 = 1;
		keyW     = 0.9f * (GXGetTexObjWidth(tex) / 10);
		keyH     = 0.9f * GXGetTexObjHeight(tex);
		for (i = 0; i < 6; i++) {
			u8 ch = work->mDigits[i];
			if (ch != ' ') {
				PSMTXTrans(tex->mMtx[0], 0.1f * decaPanelDigitCells[ch - '0'], 0.0f, 0.0f);
				tex->_38  = 1;
				u32 color = FadeColor(work->mFade);
				fn_80197800(&lbl_8025C400, tex, color, color, color, color, 320.0f + 0.9f * decaPanelDigitPos[i][0],
				            200.0f + 0.9f * decaPanelDigitPos[i][1], 0.0f, keyW, keyH, 0.0f, 0.0f, 0.0f);
			}
		}

		tex  = &work->mTexs[3];
		keyW = 0.9f * GXGetTexObjWidth(tex);
		keyH = 0.9f * GXGetTexObjHeight(tex);
		{
			u32 color = FadeColor(work->mFade);
			fn_80197800(&lbl_8025C400, tex, color, color, color, color, keyW / 3.0f + (320.0f + 0.9f * work->mCurX),
			            keyH / 3.0f + (200.0f + 0.9f * work->mCurY), 0.0f, keyW, keyH, 0.0f, 0.0f, 0.0f);
		}
		fn_8019AFA0(lbl_8025C400._294, 4);
	}
}

// DecaPanel_Update

/**
 * @note Address: stage03 .text 0xCBC
 * @note Size: 0x158
 */
extern "C" s32 CmdApplySavedObjFlags(s32 cmd, s32 argc, s32* args)
{
	// NONMATCHING: clear pass register allocation
	savedObjFlags.Apply(args[0]);
	return 0;
}

// CmdApplySavedObjFlags

/**
 * @note Address: stage03 .text 0xE14
 * @note Size: 0xF0
 */
extern "C" s32 CmdSaveObjFlag(s32 cmd, s32 argc, s32* args)
{
	s32 id = args[0];
	if (savedObjFlags.mNum < 300) {
		savedObjFlags.mEntries[savedObjFlags.mNum].mId = id;
		UnkObj* obj                                    = GetObjById(savedObjFlags.mEntries[savedObjFlags.mNum].mId);
		if (obj != NULL && (obj->mFlags & 1)) {
			if (obj->mFlags & 0x10000) {
				savedObjFlags.mEntries[savedObjFlags.mNum].mFlags |= 1;
			}
			savedObjFlags.mNum++;
		}
	}
	return 0;
}

/**
 * @note Address: stage03 .text 0xF04
 * @note Size: 0xA4
 */
extern "C" s32 CmdClearSavedObjFlags(s32 cmd, s32 argc, s32* args)
{
	savedObjFlags.Clear();
	return 0;
}

/**
 * @note Address: stage03 .text 0xFA8
 * @note Size: 0x34
 */
extern "C" s32 CmdClearObjFlagList(s32 cmd, s32 argc, s32* args)
{
	fn_801468FC(lbl_8025C400._E7DFC);
	return 0;
}

/**
 * @note Address: stage03 .text 0xFDC
 * @note Size: 0x78
 */
extern "C" s32 CmdAddObjFlagList(s32 cmd, s32 argc, s32* args)
{
	s32 i;
	for (i = 0; i < argc; i++) {
		fn_801469A8(lbl_8025C400._E7DFC, args[i]);
	}
	return 0;
}

/**
 * @note Address: stage03 .text 0x1054
 * @note Size: 0x8
 */
extern "C" s32 CmdNop(s32 cmd, s32 argc, s32* args)
{
	return 0;
}

/**
 * @note Address: stage03 .text 0x105C
 * @note Size: 0x3C
 */
extern "C" void ExitStage(void* arg)
{
	decaPanel.mState = 0;
	decaPanel.mTpl.Release();
}

/**
 * @note Address: stage03 .text 0x1098
 * @note Size: 0x28
 */
extern "C" void DrawStageHud(void* arg)
{
	DecaPanel_Update(&decaPanel);
}

/**
 * @note Address: stage03 .text 0x10C0
 * @note Size: 0x35C
 */
extern "C" void UpdateStage(s32 frames)
{
	static s32 sTimer = 0;

	sTimer += frames;
	if (fn_8001E6C8(lbl_8025C400.mSound, 0xFFFF000E)) {
		fn_801EA1A4(5.0f * (f32)sin(DEG2RAD * sTimer));
	}
	if (fn_8001E6C8(lbl_8025C400.mSound, 0xFFFF000F)) {
		fn_801EA1A4(5.0f * (f32)sin(DEG2RAD * sTimer));
	}
	if (lbl_8025C400.mObjTable.mList == NULL && HSD_Randi(5000) < 10) {
		switch (HSD_Randi(4)) {
		case 0:
			fn_8001E904(lbl_8025C400.mSound, 0x50004, 0xFF);
			break;
		case 1:
			fn_8001E904(lbl_8025C400.mSound, 0x50005, 0xFF);
			break;
		case 2:
			fn_8001E904(lbl_8025C400.mSound, 0x50006, 0xFF);
			break;
		case 3:
			fn_8001E904(lbl_8025C400.mSound, 0x50007, 0xFF);
			break;
		}
	}

	decaPanel.LoadTextures();
}

/**
 * @note Address: stage03 .text 0x141C
 * @note Size: 0x84
 */
extern "C" void InitStage(void* arg)
{
	decaPanel.mActive = 0;
	decaPanel.mState  = 1;
	decaPanel.mFade   = 0.0f;
	decaPanel.ResetInput();
}

// InitStage

/**
 * @note Address: stage03 .text 0x14A0
 * @note Size: 0xAC
 */
// static initializer for decaPanel

/**
 * @note Address: stage03 .text 0x154C
 * @note Size: 0xA8
 */
// DecaPanel::~DecaPanel, compiler made

/**
 * @note Address: stage03 .text 0x15F4
 * @note Size: 0x10
 */
// CTexObj::CTexObj, inline in the class above

/**
 * @note Address: stage03 .text 0x1604
 * @note Size: 0x48
 */
// CTexObj::~CTexObj, inline in the class above
