#ifndef _GAME_WII_LOGO_H
#define _GAME_WII_LOGO_H

// the empty destructors stay in the classes: Wii retail emits them as weak copies outside the classes' own files

#include "game/wii/ctpl.h"

// the boot logos, CGame holds one. they come from one tpl, each fades in, waits and fades
// out, the first can be skipped with a button. class name from RTTI, layout is partial
// the file the Wii logos are read through, class name and base from RTTI
class CFileLogo : public CFile {
public:
	virtual ~CFileLogo() { }       // _08 (weak)
	virtual void* Alloc(u32 size); // _0C, the top of the MEM1 arena, still unused while the logos show
	virtual void Free();           // _10, so there is nothing to give back
};

class Logo {
public:
	s32 mState;      // _00, 0 off, 15 done
	CFileLogo mFile; // _04, the Wii class has it ahead of the tpl
	CTpl mTpl;       // _F0
	f32 mAlpha;      // _2E8
	f32 mAngle;      // _2EC, turns the first logo's shine
	f32 mTimer;      // _2F0, frames the current logo has shown
	// _2F4 vtable

	virtual ~Logo() { } // _08 (weak)

	void ResetFade()
	{
		mAlpha = 0.0f;
		mAngle = 0.0f;
		mTimer = 0.0f;
	}
	bool IsActive() const { return mState >= 1 && mState < 12; } // the Wii is done at 12
	TPLDescriptor* GetDesc(s32 i) { return &mTpl.mPalette->descriptorArray[i]; }
};
STATIC_ASSERT(sizeof(Logo) == 0x2F8);

extern "C" {
void DrawCurrentLogo(Logo* logo);
void UpdateBootLogos(Logo* logo, u32 frames);
void ResetLogoFadeState(Logo* logo);
}

#endif
