#ifndef GAME_WII_TITLE_H
#define GAME_WII_TITLE_H

#include "game/wii/menuutil.h"
#include "game/wii/titledust.h"
// before xobj.h: see its note on the two CObjVec
#include "game/wii/ccameraactioneye.h"
#include "game/wii/xobjdemo.h"
#include "game/wii/menuhelpchar.h"
#include "game/wii/ctpl.h"
#include "game/wii/cgs.h"
#include "Dolphin/vec.h"
class CoordInfo;
class CCamera;
class CVec;
struct StagePlacement;
struct XObjFloor;

// the pending fatal the save system leaves for the title screen; MenuSave also fills the text at _15
struct WiiFatalInfo {
	const char* mMessage; // _00
	GXColor mFg;          // _04
	u8 _08[4];
	GXColor mBg; // _0C
	u8 _10[4];
	u8 mActive;      // _14
	char mText[160]; // _15
};
extern WiiFatalInfo gSaveFatal;

// The Wii title screen (title.cpp), CGame keeps it at _5C70. The layout follows the GameCube Title
// (game/title.h) with a vtable in front, a remembered value behind each selection the pointer can drop,
// and the pointer's panes at the end. Only what the reconstructed functions reach is here; the names are
// the GameCube ones where the member is the same.

// one letter of the name that pops in, as the GameCube StageNameChar
struct TitleNameChar {
	const char* mText; // _00
	f32 mScale;        // _04
	f32 mWait;         // _08, frames until it shrinks
	f32 mBob;          // _0C
	f32 mTilt;         // _10
};
STATIC_ASSERT(sizeof(TitleNameChar) == 0x14);

struct TitleName {
	BOOL mActive;             // _00
	s32 mCount;               // _04
	u32 mColor;               // _08
	TitleNameChar mChars[20]; // _0C
};
STATIC_ASSERT(sizeof(TitleName) == 0x19C);

// RTTI: the bases CContainCallback and MenuPad, both at _0000; the vtable (0x802E83F0) has the destructor
// and the five overriders after CContainCallback's slots
class Title : public MenuPad, public CContainCallback {
public:
	// _0000 vtable
	s32 mState;          // _0004
	s32 mMode;           // _0008
	u32 mOptionState;    // _000C, 0 choosing, 2 leaving
	s32 mTimeout;        // _0010, counts down the press-start / leave delays
	f32 mMenuAlpha;      // _0014
	f32 mTitleAlpha;     // _0018, the second fade that gates the press-start prompt
	f32 mPulseAngle;     // _001C
	s32 mHighlightDelay; // _0020, frames until the selected line starts pulsing
	u32 mSpawnIndex;     // _0024
	Cursor mCursor[2];   // _0028, both loaded from the same placement; the first one's anim drives the entries
	XObjDemo mDemo[3];   // _1388
	CTpl mTpl;           // _4118, the "title.cpp" archive the three textures come out of
	CTexObj mTex[6];     // _4310, as on the GameCube; the Wii draws three of them: logo, footer and dust
	s32 mSelection;      // _4928, the entry of the title menu, -1 while the pointer is on none
	s32 mLastSelection;  // _492C
	f32 mLoadScroll;     // _4930, the load screen's scroll position
	f32 mPanelX;         // _4934
	f32 mPanelY;         // _4938
	f32 mTargetPanelX;   // _493C
	f32 mTargetPanelY;   // _4940
	f32 _4944;           // _4944
	f32 mLoadOffset;     // _4948
	f32 _494C;           // _494C
	f32 mOffset;         // _4950
	u32 mFreeBlocks;     // _4954, the NAND's free blocks and inodes after a write
	u32 mFreeEntries;    // _4958
	s32 mResult;         // _495C, the save operation's result
	u8 _4960[4];
	u8 mReady;       // _4964, the "press start" prompt is up
	u8 mShowMessage; // _4965, the status line is being shown
	u8 mWrongDevice; // _4966, a save scan finished but no usable slot answered
	u8 _4967;
	f32 mLoadAlpha;  // _4968
	f32 mAlpha;      // _496C
	s32 mPrevMode;   // _4970
	s32 mPhase;      // _4974, the mode's own step
	s32 mDelay;      // _4978
	s32 mFile;       // _497C, the save file picked, -1 with the pointer on none
	s32 mLastFile;   // _4980
	s32 mNewestFile; // _4984, the save written last, -1 while the new-game entry was picked
	s32 mChoice;     // _4988, yes or no, -1 with the pointer on neither
	s32 mLastChoice; // _498C
	u8 _4990[4];
	s32 mChannel;      // _4994, the GameCube's card slot; cleared and never read on the Wii
	u8 mCardScanState; // _4998, where the slot scan is: 0 fresh, 1 scanning, 2 done
	u8 mSaveFound;     // _4999, a save is on the card and the second entry shows
	u8 _499A[2];
	s32 mOptionLine;        // _499C, the options line, -1 with the pointer on none
	s32 mLastOptionLine;    // _49A0
	f32 mOptionAlpha;       // _49A4, the options page's fade
	f32 mTargetOptionAlpha; // _49A8
	u8 mPointerOn;          // _49AC, the options page's two settings; OK writes them to gGame.mMenuControls
	u8 mStickOn;            // _49AD
	u8 mSavedPointerOn;     // _49AE, what they were when the page opened, cancel puts them back
	u8 mSavedStickOn;       // _49AF
	u8 _49B0[8];
	TitleDust mDust[16];       // _49B8
	s32 mHelpFadeState;        // _4B38, where the help line's fade is
	f32 mHelpAlpha;            // _4B3C
	const char* mHelpText;     // _4B40
	const char* mNextHelpText; // _4B44, the text the help line fades to
	TitleName mName;           // _4B48
	s32 mHelpCount;            // _4CE4
	MenuHelpChar mBg[20];      // _4CE8
	CbPane mPanes[11];         // _4DD8, the pointer's rectangles: [5..7] menu entries, [8..10] option lines
	f32 mOptionBar[3];         // _5148, the highlight on the options page, eased towards the line picked
	f32 mOptionBarTarget[2];   // _5154, where its second and third value go
	f32 mEntryLines[3];        // _515C, the entry underline eases
	f32 mOptionBarLines[3];    // _5168, where its first value goes, by line
	u8 mOptionBarSnap;         // _5174, the bar reached its line
	u8 mSaveError;             // _5175, a save operation's error is being shown
	u8 _5176[2];
	s32 mSaveErrorCode; // _5178
	f32 mFileSlides[3]; // _517C, the file rows sliding in

	virtual ~Title() { } // 0x8002F838
	// the pane events; vf14 stays CContainCallback's
	virtual void vf08(CbPane* pane);          // 0x8004DF38
	virtual void vf0C(CbPane* pane);          // 0x8004DF3C
	virtual void vf10(CbPane* pane);          // 0x8004E040
	virtual void vf18(nw4r::math::VEC2* pos); // 0x8004E374
	virtual void vf1C(nw4r::math::VEC2* pos); // 0x8004E378

	void ClearSelections();   // 0x8004E37C
	void RestoreSelections(); // 0x8004E430

	void State0(u32 frames);
	void State1(u32 frames);
	void State2(u32 frames);
	void State3(u32 frames);
	void State4(u32 frames);
	void State5(u32 frames);
	void State6(u32 frames);
	void State7(u32 frames);
	void State8(u32 frames);
	void State9(u32 frames);
	void State10(u32 frames);
	void State11(u32 frames);
	void State12(u32 frames);
	void State13(u32 frames);
	void State14(u32 frames);
	void State15(u32 frames);
	void State16(u32 frames);
	void State17(u32 frames);
	void State18(u32 frames);
	void State19(u32 frames);
	void State20(u32 frames);
	void State21(u32 frames);
	void State22(u32 frames);
	void State23(u32 frames);
	void State24(u32 frames);
	void State25(u32 frames);
	// the Wii's two modes past the GameCube's, gTitleModeUpdates' last entries (names ours, by the table)
	void State26(u32 frames);
	void State27(u32 frames);

	void UpdateSelections();

	void SetMode(s32 mode)
	{
		mPrevMode = mMode;
		mMode     = mode;
		mPhase    = 0;
	}
};

extern "C" void UpdateTitleOptions(Title* title, u32 frames);

extern "C" {
void ResetTitleScreenState(Title* title);
void DrawTitleScreen(Title* title);
void InitTitleScreen(Title* title);
void UpdateTitleScreen(Title* title, u32 frames);
}

#endif
