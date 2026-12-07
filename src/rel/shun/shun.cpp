#include "game/cgame.h"
#include "game/cjobj.h"
#include "game/cjobjset.h"
#include "game/xchr.h"
#include "game/evt.h"
#include "game/infoscrn.h"
#include "Version.h"
extern "C" {
#include <sysdolphin/aobj.h>
#include <sysdolphin/mtx.h>
}

struct SavedObjFlag {
	s32 mId;  // _00
	u8 mFlag; // _04
};

struct SavedObjFlagList {
	void Apply(s32 mode);

	SavedObjFlag mEntries[0x100]; // _00
	s32 mCount;                   // _800
};

extern "C" void fn_800F53F8(s32);
extern "C" void SetFafaPartVisibility(s32 arg);

static XObj* ShunFindObj(s16 id)
{
	if (lbl_8025C400._5D080 != NULL) {
		return fn_8007F570(&lbl_8025C400._5D080, id);
	}
	return NULL;
}

struct OnOffWork {
	s32 _00;      // _00
	u8 _04[0x4];  // _04
	s32 _08;      // _08
	u8 _0C[0x2C]; // _0C
	CVec _38[3];  // _38
	s32 _68;      // _68
	u8 _6C[0xC];  // _6C
	s32 _78;      // _78
	s32 _7C;      // _7C
	u8 _80[0x4];  // _80
	s32 _84;      // _84
	CStatus _88;  // _88
};

static SavedObjFlagList savedObjFlags;
static OnOffWork onOffWork;

extern "C" {
s32 CmdSetJunkUnkoFlag(s32 cmd, s32 count, s32* args);
s32 CmdApplySavedObjFlags(s32 cmd, s32 count, s32* args);
s32 CmdSaveObjFlag(s32 cmd, s32 count, s32* args);
s32 CmdClearSavedObjFlags(s32 cmd, s32 count, s32* args);
s32 CmdSetOrGetTimer(s32 cmd, s32 count, s32* args);
s32 CmdSetTimerRunning(s32 cmd, s32 count, s32* args);
s32 CmdShowTimer(s32 cmd, s32 count, s32* args);
s32 CmdSetFafaPartVisibility(s32 cmd, s32 count, s32* args);
s32 CmdCheckOnOffFlag(s32 cmd, s32 count, s32* args);
s32 CmdStartOnOff2(s32 cmd, s32 count, s32* args);
s32 CmdStartOnOff1(s32 cmd, s32 count, s32* args);
s32 CmdStartOnOff0(s32 cmd, s32 count, s32* args);
s32 CmdResetOnOff(s32 cmd, s32 count, s32* args);
s32 CmdPrintArgs(s32 cmd, s32 count, s32* args);
void fn_3_7F0(void* arg);
void DrawStageHud(void* arg);
void UpdateStage(void* arg);
void InitStage(void* arg);

typedef void (*RelSlotFunc)(void* arg);
typedef s32 (*RelCmdFunc)(s32 cmd, s32 count, s32* args);

RelSlotFunc _prolog_slots[7] = { InitStage, UpdateStage, NULL, NULL, DrawStageHud, fn_3_7F0, NULL };
RelCmdFunc _prolog_cmds[]    = {
    CmdPrintArgs,          CmdResetOnOff,      CmdStartOnOff0,           CmdStartOnOff1,
    CmdStartOnOff2,        CmdCheckOnOffFlag,  CmdSetFafaPartVisibility, CmdShowTimer,
    CmdSetTimerRunning,    CmdSetOrGetTimer,   CmdClearSavedObjFlags,    CmdSaveObjFlag,
    CmdApplySavedObjFlags, CmdSetJunkUnkoFlag,
};
}

// todo: cleanup
/**
 * @note Address: N/A
 * @note Size: ?
 */
inline void SavedObjFlagList::Apply(s32 mode)
{
	s32 i;
	XObj* obj;

	if (mode != 0) {
		if (mCount > 0) {
			for (i = 0; i < mCount; i++) {
				if (mEntries[i].mId == -1) {
					break;
				}
				obj = ShunFindObj(mEntries[i].mId);
				if (mEntries[i].mFlag & 1) {
					obj->mStatus.mFlags |= 0x10000;
				}
			}
		}
	} else {
		if (mCount > 0) {
			for (i = 0; i < mCount; i++) {
				if (mEntries[i].mId == -1) {
					break;
				}
				obj = ShunFindObj(mEntries[i].mId);
				obj->mStatus.mFlags &= ~0x10000ULL;
			}
		}
	}
}

/**
 * @note Address: shun .text 0x0
 * @note Size: 0x40
 */
extern "C" s32 CmdSetJunkUnkoFlag(s32 cmd, s32 count, s32* args)
{
	if (args[0] != 0) {
		fn_800F53F8(1);
	} else {
		fn_800F53F8(0);
	}
	return 0;
}

/**
 * @note Address: shun .text 0x40
 * @note Size: 0x158
 */
extern "C" s32 CmdApplySavedObjFlags(s32 cmd, s32 count, s32* args)
{
	// NONMATCHING: clear pass register allocation
	savedObjFlags.Apply(args[0]);
	return 0;
}
// CmdApplySavedObjFlags

/**
 * @note Address: shun .text 0x198
 * @note Size: 0xF0
 */
extern "C" s32 CmdSaveObjFlag(s32 cmd, s32 count, s32* args)
{
	s32 id = args[0];
	XObj* obj;

	if (savedObjFlags.mCount < 0x100) {
		savedObjFlags.mEntries[savedObjFlags.mCount].mId = id;
		obj                                              = ShunFindObj(savedObjFlags.mEntries[savedObjFlags.mCount].mId);
		if (obj != NULL && (obj->mStatus.mFlags & 1)) {
			if (obj->mStatus.mFlags & 0x10000) {
				savedObjFlags.mEntries[savedObjFlags.mCount].mFlag |= 1;
			}
			savedObjFlags.mCount++;
		}
	}
	return 0;
}

/**
 * @note Address: shun .text 0x288
 * @note Size: 0xB0
 */
extern "C" s32 CmdClearSavedObjFlags(s32 cmd, s32 count, s32* args)
{
	s32 i;

	savedObjFlags.mCount = 0;
	for (i = 0; i < ARRAY_SIZE(savedObjFlags.mEntries); i++) {
		savedObjFlags.mEntries[i].mId   = -1;
		savedObjFlags.mEntries[i].mFlag = 0;
	}
	return 0;
}

/**
 * @note Address: N/A
 * @note Size: unknown
 */
// UNUSED FUNCTION
// stripped function that used a CJObj. mwcc puts header inlines after their first
// user, that's why the CJObj dtor follows CmdClearSavedObjFlags. same in stage07
extern "C" void UnusedCJObjUser(void)
{
	CJObj jobj;
}

/**
 * @note Address: shun .text 0x338
 * @note Size: 0x88
 */
// CJObj::~CJObj, inline in game/cjobj.h

/**
 * @note Address: shun .text 0x3C0
 * @note Size: 0x48
 */
// CVec::~CVec, emitted from the class

/**
 * @note Address: shun .text 0x408
 * @note Size: 0x6C
 */
extern "C" s32 CmdSetOrGetTimer(s32, s32, s32* args)
{
	s32 result = 0;

	if (args[0] != 0) {
		InfoScrn_SetTimerHundredths(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn), args[1]);
	} else {
		result = InfoScrn_GetTimerHundredths(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn));
	}
	return result;
}

/**
 * @note Address: shun .text 0x474
 * @note Size: 0x58
 */
extern "C" s32 CmdSetTimerRunning(s32, s32, s32* args)
{
	if (args[0] != 0) {
		InfoScrn_StartTimer(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn));
	} else {
		InfoScrn_StopTimer(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn));
	}
	return 0;
}

/**
 * @note Address: shun .text 0x4CC
 * @note Size: 0x68
 */
extern "C" s32 CmdShowTimer(s32, s32, s32* args)
{
	if (args[0] != 0) {
		InfoScrn_ApplyTimerHudCommand(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn), TRUE, 1);
	} else {
		InfoScrn_ApplyTimerHudCommand(reinterpret_cast<InfoScrn*>(lbl_8025C400.mInfoScrn), FALSE, 1);
	}
	return 0;
}

/**
 * @note Address: shun .text 0x534
 * @note Size: 0x28
 */
extern "C" s32 CmdSetFafaPartVisibility(s32 cmd, s32 count, s32* args)
{
	SetFafaPartVisibility(args[0]);
	return 0;
}

/**
 * @note Address: shun .text 0x55C
 * @note Size: 0x24
 */
extern "C" s32 CmdCheckOnOffFlag(s32 cmd, s32 count, s32* args)
{
	if (onOffWork._88.Check(1)) {
		return 1;
	}
	return 0;
}

/**
 * @note Address: shun .text 0x580
 * @note Size: 0xA8
 */
extern "C" s32 CmdStartOnOff2(s32 cmd, s32 count, s32* args)
{
	XObjChr* obj = lbl_8025C400.mPlayer;

	obj->_980.mFlags = 0x40000000;
	obj->mPadReset   = FALSE;
	obj->SetAnim(0x3E, FALSE, NULL, NULL, NULL, 0.0f, 2.0f, 0.0f, 10.0f);
	onOffWork._68 = 0;
	onOffWork._84 = 2;
	return 0;
}

/**
 * @note Address: shun .text 0x628
 * @note Size: 0xA8
 */
extern "C" s32 CmdStartOnOff1(s32 cmd, s32 count, s32* args)
{
	XObjChr* obj = lbl_8025C400.mPlayer;

	obj->_980.mFlags = 0x40000000;
	obj->mPadReset   = FALSE;
	obj->SetAnim(0x3E, FALSE, NULL, NULL, NULL, 0.0f, 2.0f, 0.0f, 10.0f);
	onOffWork._68 = 0;
	onOffWork._84 = 1;
	return 0;
}

/**
 * @note Address: shun .text 0x6D0
 * @note Size: 0xA4
 */
extern "C" s32 CmdStartOnOff0(s32 cmd, s32 count, s32* args)
{
	XObjChr* obj = lbl_8025C400.mPlayer;

	obj->_980.mFlags = 0x40000000;
	obj->mPadReset   = FALSE;
	obj->SetAnim(0x3E, FALSE, NULL, NULL, NULL, 0.0f, 2.0f, 0.0f, 10.0f);
	onOffWork._68 = 0;
	onOffWork._84 = 0;
	return 0;
}

/**
 * @note Address: shun .text 0x774
 * @note Size: 0x2C
 */
extern "C" s32 CmdResetOnOff(s32 cmd, s32 count, s32* args)
{
	onOffWork._00        = 0x708;
	onOffWork._08        = 0;
	onOffWork._78        = 0;
	onOffWork._7C        = 0;
	onOffWork._88.mFlags = 0;
	return 0;
}

/**
 * @note Address: shun .text 0x7A0
 * @note Size: 0x50
 */
extern "C" s32 CmdPrintArgs(s32 cmd, s32 count, s32* args)
{
	int i;

	// body compiled out
	for (i = 0; i < count; i++) { }
	return 0;
}

/**
 * @note Address: shun .text 0x7F0
 * @note Size: 0x4
 */
extern "C" void fn_3_7F0(void* arg)
{
}

/**
 * @note Address: shun .text 0x7F4
 * @note Size: 0x4
 */
extern "C" void DrawStageHud(void* arg)
{
}

/**
 * @note Address: shun .text 0x7F8
 * @note Size: 0x4
 */
extern "C" void UpdateStage(void* arg)
{
}

/**
 * @note Address: shun .text 0x7FC
 * @note Size: 0x4
 */
extern "C" void InitStage(void* arg)
{
}

/**
 * @note Address: shun .text 0x800
 * @note Size: 0xD4
 */
// CJObj::SetTranslateX, inline in game/cjobj.h
// SetTranslateX__5CJObjFfl

/**
 * @note Address: shun .text 0x8D4
 * @note Size: 0xD4
 */
// CJObj::SetTranslateY, inline in game/cjobj.h
// SetTranslateY__5CJObjFfl

/**
 * @note Address: shun .text 0x9A8
 * @note Size: 0xD4
 */
// CJObj::SetTranslateZ, inline in game/cjobj.h
// SetTranslateZ__5CJObjFfl

/**
 * @note Address: shun .text 0xA7C
 * @note Size: 0xD4
 */
// CJObj::SetScaleX, inline in game/cjobj.h
// SetScaleX__5CJObjFfl

/**
 * @note Address: shun .text 0xB50
 * @note Size: 0xD4
 */
// CJObj::SetScaleY, inline in game/cjobj.h
// SetScaleY__5CJObjFfl

/**
 * @note Address: shun .text 0xC24
 * @note Size: 0xD4
 */
// CJObj::SetScaleZ, inline in game/cjobj.h
// SetScaleZ__5CJObjFfl

/**
 * @note Address: shun .text 0xCF8
 * @note Size: 0x1A8
 */
// CJObj::SetRotationX, inline in game/cjobj.h
// SetRotationX__5CJObjFfl

/**
 * @note Address: shun .text 0xEA0
 * @note Size: 0x1A8
 */
// CJObj::SetRotationY, inline in game/cjobj.h
// SetRotationY__5CJObjFfl

/**
 * @note Address: shun .text 0x1048
 * @note Size: 0x1A8
 */
// CJObj::SetRotationZ, inline in game/cjobj.h
// SetRotationZ__5CJObjFfl

/**
 * @note Address: shun .text 0x11F0
 * @note Size: 0x178
 */
// CJObj::SetTranslate, inline in game/cjobj.h
// SetTranslate__5CJObjFfffl

/**
 * @note Address: shun .text 0x1368
 * @note Size: 0x158
 */
// CJObj::SetTranslate, inline in game/cjobj.h
// SetTranslate__5CJObjFRC3Vecl

/**
 * @note Address: shun .text 0x14C0
 * @note Size: 0x178
 */
// CJObj::SetScale, inline in game/cjobj.h
// SetScale__5CJObjFfffl

/**
 * @note Address: shun .text 0x1638
 * @note Size: 0x158
 */
// CJObj::SetScale, inline in game/cjobj.h
// SetScale__5CJObjFRC3Vecl

/**
 * @note Address: shun .text 0x1790
 * @note Size: 0x22C
 */
// CJObj::SetRotation, inline in game/cjobj.h
// SetRotation__5CJObjFfffl

/**
 * @note Address: shun .text 0x19BC
 * @note Size: 0x20C
 */
// CJObj::SetRotation, inline in game/cjobj.h

/**
 * @note Address: shun .text 0x1BC8
 * @note Size: 0x80
 */
// CJObj::SetAnimRate, inline in game/cjobj.h

/**
 * @note Address: shun .text 0x1C48
 * @note Size: 0x74
 */
// the static initializer for onOffWork

/**
 * @note Address: shun .text 0x1CBC
 * @note Size: 0x78
 */
// OnOffWork's implicit destructor

/**
 * @note Address: shun .text 0x1D34
 * @note Size: 0x48
 */
// CStatus::~CStatus, emitted from the class

/**
 * @note Address: shun .text 0x1D7C
 * @note Size: 0x10
 */
// CVec::CVec, emitted from the class
