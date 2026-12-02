#ifndef _GAME_WII_OCTAMENU_H
#define _GAME_WII_OCTAMENU_H

#include "types.h"
#include "game/wii/xobj.h"

// Wii OXMenu - partial: the destructor destroys OXMenuMark mMark[2] at _18 with
// element stride 0x9B8 (retail __destroy_arr in 0x800C1348). The mark has the
// GameCube usa/europe layout: three floats and a counter ahead of the embedded
// object; the retail ctor inlines the whole XObj construction.
struct OXMenuMark {
	f32 mSpin;  // _00
	f32 mTilt;  // _04
	f32 mScale; // _08
	u32 _0C;    // _0C, the GameCube's dropped random angle
	XObj mObj;  // _10

	OXMenuMark();
	~OXMenuMark();
};
STATIC_ASSERT(sizeof(OXMenuMark) == 0x9B8);

// the yes/no menu CMsg__cmd_QUESTION opens on the player, the GameCube's mOXMenu. its input poll
// is HandleOXMenuInput at 0x800EF58C
class OXMenu {
public:
	s32 mLoadStep;       // _00, the GameCube's
	s32 mStarted;        // _04
	s32 mCrossMask;      // _08
	s32 mSelectedIndex;  // _0C
	s32 _10;             // _10, -1 while nothing is picked
	f32 mFade;           // _14, cleared on reset
	OXMenuMark mMark[2]; // _18
	XObj* mChr;          // _1388
	f32 mStartRot;       // _138C, the chr's y rotation when it opened
	s32 mConfirmedIndex; // _1390
	// _1394 vtable

	OXMenu();          // 0x800C1098, defined in xobj_ut.cpp
	virtual ~OXMenu(); // defined in xobj_ut.cpp
};
STATIC_ASSERT(sizeof(OXMenu) == 0x1398);

#endif
