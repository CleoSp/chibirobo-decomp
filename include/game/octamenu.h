#ifndef _GAME_OCTAMENU_H
#define _GAME_OCTAMENU_H

#include "game/xobj.h"
#include "game/cptcl.h"

// chibi robo's ring menus, class names from RTTI. AtcMenu picks the attachment, DrsMenu the
// costume, OXMenu is the yes/no pick with the two spinning marks. all of them live in XObjChr

class XObjChr;

// one item on the ring
struct OctaMenuItem {
	s32 mType;           // _00, attachment or costume id
	s32 mAvailable;      // _04
	f32 _08;             // _08, spin, the pulse phase while it's selected
	f32 _0C;             // _0C
	f32 mIconScale;      // _10, controls icon size and ring radius
	f32 mLabelFade;      // _14
	f32 mScrollPosition; // _18
	f32 mScrollTarget;   // _1C
	u8 _20[0x28 - 0x20]; // _20
};
STATIC_ASSERT(sizeof(OctaMenuItem) == 0x28);

struct OctaMenuGlyph {
	const char* mText;  // _00, points into the current label buffer during a draw
	f32 mWobblePhase;   // _04
	f32 mRotationPhase; // _08
};
STATIC_ASSERT(sizeof(OctaMenuGlyph) == 0xC);

class OctaMenu {
public:
	s32 mOpen;              // _00, above 0 while open, below 0 while it closes
	s32 mCursorIndex;       // _04
	f32 mVisibility;        // _08, scales the ring and its opacity
	f32 _0C;                // _0C, glow, 1 when opened from the pad
	u32 _10;                // _10
	OctaMenuItem mItems[8]; // _14
	f32 mPulsePhase;        // _154, wraps at 2
	f32 _158;               // _158, ring center on screen
	f32 _15C;               // _15C
	f32 mSelectionMarkerX;  // _160
	f32 mSelectionMarkerY;  // _164
	XObjChr* mChr;          // _168
	f32 _16C;               // _16C, mChr's heading when it opened
	s32 mLabelGlyphCount;   // _170
#if defined(VERSION_JP)
	OctaMenuGlyph mLabelGlyphs[20]; // _174
#else
	OctaMenuGlyph mLabelGlyphs[22]; // _174
#endif
	// _27C vtable, _264 in japan

	OctaMenu() { mChr = NULL; }

	virtual ~OctaMenu();                            // _08
	virtual void Open(s32 item);                    // _0C
	virtual void Select(s32 dir);                   // _10
	virtual void vf14();                            // _14
	virtual void vf18();                            // _18
	virtual void ConfirmSelection();                // _1C
	virtual s32 GetItemIconTextureIndex(s32 index); // _20
	virtual const char* GetItemLabel(s32 index);    // _24
	virtual u32 GetItemColor(s32 index);            // _28
	virtual u8 IsItemEquipped(s32 index);           // _2C

	s32 mMenuType;         // _280, _268 in japan
	f32 mScrollY;          // _284, vertical offset from the normal carousel center
	s32 mScrollStart;      // _288, first slot in the carousel
	s32 mQueuedStartItem;  // _28C, queued start item, -1 for none
	s32 mFocus;            // _290, 0 when the ring has focus
	f32 mHeadTurnOverride; // _294, _27C in japan
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(OctaMenu) == 0x280);
#else
STATIC_ASSERT(sizeof(OctaMenu) == 0x298);
#endif

class AtcMenu : public OctaMenu {
public:
	virtual ~AtcMenu();                             // _08
	virtual void Open(s32 item);                    // _0C
	virtual void vf18();                            // _18
	virtual void ConfirmSelection();                // _1C
	virtual s32 GetItemIconTextureIndex(s32 index); // _20
	virtual const char* GetItemLabel(s32 index);    // _24
	virtual u32 GetItemColor(s32 index);            // _28
	virtual u8 IsItemEquipped(s32 index);           // _2C
};

class DrsMenu : public OctaMenu {
public:
	virtual ~DrsMenu();                             // _08
	virtual void Open(s32 item);                    // _0C
	virtual void vf18();                            // _18
	virtual void ConfirmSelection();                // _1C
	virtual s32 GetItemIconTextureIndex(s32 index); // _20
	virtual const char* GetItemLabel(s32 index);    // _24
	virtual u32 GetItemColor(s32 index);            // _28
	virtual u8 IsItemEquipped(s32 index);           // _2C
};

// one of OXMenu's marks. usa and europe give each mark its own object
struct OXMenuMark {
	f32 mSpin;  // _00
	f32 mTilt;  // _04
	f32 mScale; // _08
#if !defined(VERSION_JP)
	u32 _0C;   // _0C
	XObj mObj; // _10
#endif

	OXMenuMark();
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(OXMenuMark) == 0xC);
#else
STATIC_ASSERT(sizeof(OXMenuMark) == 0x990);
#endif

// offsets are usa, japan has no _00 or _14 and its marks are only 0xC each
class OXMenu {
public:
#if !defined(VERSION_JP)
	u32 _00; // _00
#endif
	BOOL mStarted; // _04
	s32 _08;       // _08
	s32 _0C;       // _0C
	f32 mFade;     // _10
#if !defined(VERSION_JP)
	u32 _14; // _14
#endif
	OXMenuMark mMark[2]; // _18
	XObj* mChr;          // _1338, _28 in japan
	f32 mStartRot;       // _133C, the chr's y rotation when it opened
	u32 _1340;           // _1340
	// _1344 vtable, _34 in japan

	OXMenu() { mChr = NULL; }

	virtual ~OXMenu(); // _08 (weak)
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(OXMenu) == 0x38);
#else
STATIC_ASSERT(sizeof(OXMenu) == 0x1348);
#endif

#endif
