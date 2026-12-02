// The boot logos: CFileLogo's buffer and the Logo functions that read, fade and draw them.
#include "game/wii/cgame.h"
#include "game/wii/cgs.h"
#include "game/wii/cprimitive.h"
#include "game/wii/cpadact.h"
#include "game/wii/logo.h"
#include <stdio.h>

// the screen layout globals wii/init.cpp fills in from the console's settings
extern s32 gRefreshRate;
extern s32 gPointerScreenWidth;
extern s32 gPointerScreenHeight;

/**
 * @note Address: 0x80044508
 * @note Size: 0x14
 */
void* CFileLogo::Alloc(u32 size)
{
	return (u8*)gGame.mMem1ArenaHi - size;
}

/**
 * @note Address: 0x8004451C
 * @note Size: 0x18
 */
void CFileLogo::Free()
{
	if (mBuffer != NULL) {
		mBuffer = NULL;
	}
}

/**
 * @note Address: 0x80044534
 * @note Size: 0x1C
 */
// Logo's init
extern "C" void ResetLogoFadeState(Logo* logo)
{
	logo->mState = 0;
	logo->ResetFade();
}

/**
 * @note Address: 0x80044550
 * @note Size: 0x33C
 */
// Logo::Update, reads the logos in, then fades the first in and out. it stays until a button
// other than HOME is pressed; the two logos behind it are skipped on the Wii
extern "C" void UpdateBootLogos(Logo* logo, u32 frames)
{
	switch (logo->mState) {
	case 1:
		logo->mState = 2;
	case 2: {
		char path[64];
		const char* suffix = "";
		sprintf(path, "tpl/logo%s%s.tpl", gGame.mAspectRatio == 1 ? "w" : "", suffix);
		if (!logo->mFile.ReadEx(path, 0, 0)) {
			break;
		}
		logo->mTpl.Bind(logo->mFile.mBuffer);
		logo->mState = 3;
		logo->ResetFade();
	}
	case 3:
		if (logo->mAlpha < 1.0f && (logo->mAlpha += (1.0f / (0.5f * (f32)gRefreshRate)) * frames) > 1.0f) {
			logo->mAlpha = 1.0f;
		}
		if (logo->mAlpha != 1.0f) {
			break;
		}
		logo->mState = 4;
	case 4:
		logo->mTimer += frames;
		if (logo->mTimer >= (f32)gRefreshRate) {
			if ((logo->mAngle += (DEG2RAD * (180.0f / (f32)gRefreshRate)) * frames) >= 3.1415927f) {
				logo->mAngle = 0.0f;
			}
			BOOL done = logo->mTimer >= 20.0f * (f32)gRefreshRate
			              ? TRUE
			              : (gWiiPointer.mTrigger != 0 && !(gWiiPointer.mTrigger & ((u64)1 << RemoteHome)));
			if (!done) {
				break;
			}
		} else {
			break;
		}
		logo->mState = 5;
	case 5:
		if (logo->mAlpha > 0.0f && (logo->mAlpha -= (1.0f / (0.5f * (f32)gRefreshRate)) * frames) < 0.0f) {
			logo->mAlpha = 0.0f;
		}
		if (logo->mAlpha == 0.0f) {
			logo->mState = 6;
			logo->ResetFade();
		}
		break;
	case 6:
		logo->mState = 9;
	case 9:
		if (logo->mAlpha == 0.0f) {
			logo->mState = 12;
			logo->ResetFade();
			logo->mFile.Close();
			logo->mTpl.Close();
		}
		break;
	case 12:
		break;
	}
}

/**
 * @note Address: 0x8004488C
 * @note Size: 0x74C
 */
// NONMATCHING: float regalloc, as in the GameCube function: retail keeps width, height, x and y in
// f30, f31, f28, f29 for the first logo and in f31, f30, f29, f28 for the other two; this build in
// f31, f30, f29, f28 and f28, f29, f30, f31
// Logo::Draw, the current logo centred on the screen at its alpha
extern "C" void DrawCurrentLogo(Logo* logo)
{
	if (logo->IsActive() && ((CBase*)&gGame)->vf5C()) {
		if (logo->mAlpha > 0.0f) {
			SetGsChannelEnabled(&gGame.mGs, 0, 0);
			gGame.mGs.mCurRenderState->SetColorUpdate(GX_TRUE);
			gGame.mGs.mCurRenderState->SetAlphaUpdate(GX_FALSE);
			gGame.mGs.mCurRenderState->SetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 255);
			gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
			gGame.mGs.mCurRenderState->SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
			gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
			CTexObj tex;
			if (logo->mState == 3 || logo->mState == 4 || logo->mState == 5) {
				s32 index;
				switch (logo->mState) {
				case 3:
					index = 0;
					break;
				case 4:
				case 5:
					if (logo->mTimer < 5.0f * (f32)gRefreshRate) {
						index = 0;
					} else if (logo->mTimer < 10.0f * (f32)gRefreshRate) {
						index = 1;
					} else {
						index = !(logo->mTimer < 15.0f * (f32)gRefreshRate);
					}
					break;
				}
				logo->mTpl.mTex.Init(logo->GetDesc(index), 0);
				tex       = logo->mTpl.mTex;
				f32 w     = GXGetTexObjWidth(&tex);
				f32 h     = GXGetTexObjHeight(&tex);
				f32 x     = gPointerScreenWidth / 2;
				f32 y     = gPointerScreenHeight / 2;
				u32 color = (u32)(255.0f * logo->mAlpha) | 0xFFFFFF00;
				DrawGsTexturedQuad(&gGame.mGs, &tex, color, color, color, color, x, y, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			}
			if (logo->mState == 6 || logo->mState == 7 || logo->mState == 8) {
				logo->mTpl.mTex.Init(logo->GetDesc(2), 0);
				tex       = logo->mTpl.mTex;
				f32 w     = GXGetTexObjWidth(&tex);
				f32 h     = GXGetTexObjHeight(&tex);
				f32 x     = gPointerScreenWidth / 2;
				f32 y     = h / 2.0f + 154.0f;
				u32 color = (u32)(255.0f * logo->mAlpha) | 0x0046FF00;
				DrawGsTexturedQuad(&gGame.mGs, &tex, color, color, color, color, x, y, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			}
			if (logo->mState == 9 || logo->mState == 10 || logo->mState == 11) {
				logo->mTpl.mTex.Init(logo->GetDesc(3), 0);
				tex       = logo->mTpl.mTex;
				f32 w     = GXGetTexObjWidth(&tex);
				f32 h     = GXGetTexObjHeight(&tex);
				f32 x     = gPointerScreenWidth / 2;
				f32 y     = gPointerScreenHeight / 2;
				u32 color = (u32)(255.0f * logo->mAlpha) | 0xFFFFFF00;
				DrawGsTexturedQuad(&gGame.mGs, &tex, color, color, color, color, x, y, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			}
			gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
		}
		((CBase*)&gGame)->vf54();
	}
}
