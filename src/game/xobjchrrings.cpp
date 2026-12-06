#include "game/cgame.h"
#include "game/cgs.h"
#include "game/globals.h"
#include "game/csound.h"
#include "game/gmath.h"
#include "game/video.h"
#include "game/xchr.h"
#include "game/xpad.h"
#include <sdk/dolphin/pad.h>
#include <math.h>

extern "C" {
void fn_80097284(XObjChrMenu* menu, s32 result);
void fn_80099224(OctaMenu* ring);
#if defined(VERSION_JP)
extern const f32 lbl_80227134[4];
extern const f32 lbl_80227144[4];
#else
extern const f32 lbl_80227ACC[4];
extern const f32 lbl_80227ADC[4];
#endif
void fn_8009B11C(OctaMenu* ring, u32 frames);
s32 fn_8009B9E0(OctaMenu* ring, BOOL readPad);
}

#if defined(VERSION_JP)
static const s32 RING_MARKER_TEXTURE = 108;
static const s32 BUTTON_TEXTURE      = 117;
static const f32 BUTTON_TEXTURE_STEP = 1.0f / 14.0f;
#else
static const s32 RING_MARKER_TEXTURE = 110;
static const s32 BUTTON_TEXTURE      = 119;
static const f32 BUTTON_TEXTURE_STEP = 1.0f / 17.0f;
#endif

/**
 * @note Address: 0x80097378
 * @note Size: 0x7D8
 */
extern "C" void fn_80097378(XObjChrMenu* menu)
{
	// Draw the focused ring last so its items cover the other ring.
	if (menu->mSel == 0) {
		fn_80099224(&menu->mDrs);
		fn_80099224(&menu->mAtc);
	} else {
		fn_80099224(&menu->mAtc);
		fn_80099224(&menu->mDrs);
	}

	CGame& game = lbl_8025C400;
	CGs* gs     = (CGs*)game.mGs;
	CTpl* tpl   = (CTpl*)game.mTpl;
	if (menu->mAtc.mMenuType == 3) {
		if (menu->mSel == 0) {
			menu->mMarkerTargetY = menu->mAtc.mSelectionMarkerY;
			menu->mMarkerTargetX = menu->mAtc.mSelectionMarkerX;
		} else if (menu->mSel == 1) {
			menu->mMarkerTargetY = menu->mDrs.mSelectionMarkerY;
			menu->mMarkerTargetX = menu->mDrs.mSelectionMarkerX;
		} else {
			menu->mMarkerTargetY = 0.0f;
			menu->mMarkerTargetX = 0.0f;
		}

		if (menu->mHelpFade < 1.0f) {
			menu->mMarkerY = menu->mMarkerTargetY;
			menu->mMarkerX = menu->mMarkerTargetX;
		} else {
			menu->mMarkerY += 0.7f * (menu->mMarkerTargetY - menu->mMarkerY);
			menu->mMarkerX += 0.7f * (menu->mMarkerTargetX - menu->mMarkerX);
		}

		const f32 size   = 40.0f * menu->mHelpFade;
		const f32 x      = menu->mMarkerX;
		const f32 y      = menu->mMarkerY;
		const f32 left   = 8.0f + (x - size);
		const f32 top    = 8.0f + (y - size);
		const f32 right  = (x + size) - 8.0f;
		const f32 bottom = (y + size) - 8.0f;
		fn_8019B464(gs->mCurRenderMode, TRUE, 5, FALSE);
		const u32 alpha = (u32)(255.0f * menu->mHelpFade);
		fn_80198614(gs, left, top, 0.0f, alpha, right, top, 0.0f, alpha, right, bottom, 0.0f, alpha, left, bottom, 0.0f, alpha);

		fn_8019B464(gs->mCurRenderMode, TRUE, 1, FALSE);
		fn_8019AFA0(gs->mCurTevStage, 0);
		TPLPalette* palette = (TPLPalette*)tpl->mBuffer;
		CTexObj marker      = tpl->mTex.Init(&palette->descriptorArray[RING_MARKER_TEXTURE], 0);
		const u32 color     = 0xFFFFFF00 | (u32)(255.0f * menu->mHelpFade);
		fn_80197800(gs, &marker, color, color, color, color, x, y, 1.0f, 2.0f * size, 2.0f * size, 0.0f, 0.0f, 0.0f);
		fn_8019AFA0(gs->mCurTevStage, 4);
		fn_8019B464(gs->mCurRenderMode, TRUE, 3, FALSE);
	} else {
		struct HelpLabel {
			s32 mIconIndex;
			const char* mText;
		};
		HelpLabel labels[]              = { { 8, NULL }, { 5, NULL }, { 5, NULL } };
		labels[0].mText                 = GetLocalizedInterfaceText(9);
		labels[1].mText                 = GetLocalizedInterfaceText(10);
		labels[2].mText                 = GetLocalizedInterfaceText(11);
		const s32 selectionLabels[2][2] = { { 0, 1 }, { 0, 2 } };
#if defined(VERSION_JP)
		const f32* const outlineX = lbl_80227134;
		const f32* const outlineY = lbl_80227144;
#else
		const f32* const outlineX = lbl_80227ACC;
		const f32* const outlineY = lbl_80227ADC;
#endif
		const f32 textSize = 20.0f;
		const f32 right    = 608.0f + 100.0f * (1.0f - (f32)sin(HALF_PI * menu->mHelpFade));
		for (s32 line = 0; line < 2; ++line) {
			const s32 label = selectionLabels[menu->mSel][line];
			const f32 x     = right - fn_801968BC(gs, labels[line].mText, TRUE, textSize);
			const f32 y     = 46.0f + 24.0f * line;
			for (s32 corner = 0; corner < 4; ++corner) {
				const u32 alpha = (u32)(255.0f * menu->mHelpFade);
				fn_80196610(&game, alpha, labels[label].mText, x + outlineX[corner], y + outlineY[corner], 0.0f, textSize, textSize);
			}
			const u32 textColor = 0xFFFFFF00 | (u32)(255.0f * menu->mHelpFade);
			fn_80196610(&game, textColor, labels[label].mText, x, y, 0.0f, textSize, textSize);

			TPLPalette* palette = (TPLPalette*)tpl->mBuffer;
			CTexObj icon        = tpl->mTex.Init(&palette->descriptorArray[BUTTON_TEXTURE], 0);
			PSMTXScale(icon.mMtx[1], BUTTON_TEXTURE_STEP, 1.0f, 1.0f);
			PSMTXTrans(icon.mMtx[0], labels[label].mIconIndex * BUTTON_TEXTURE_STEP, 0.0f, 0.0f);
			icon.mMtxDirty = TRUE;
			fn_8019AFA0(gs->mCurTevStage, 0);
			const u32 iconColor = 0xFFFFFF00 | (u32)(255.0f * menu->mHelpFade);
			fn_80197800(gs, &icon, iconColor, iconColor, iconColor, iconColor, x - 12.0f, y + 10.0f, 0.0f, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f);
			fn_8019AFA0(gs->mCurTevStage, 4);
		}
	}
}

static inline bool RingCanTakeFocus(const OctaMenu& ring)
{
	return ring.mOpen > 1 && (ring._0C == 0.0f || ring._0C == 1.0f);
}

static inline void SetRingFocus(XObjChrMenu& menu, s32 selection)
{
	menu.mSel = selection;
	if (menu.mSel == 0) {
		menu.mAtc.mFocus       = 0;
		menu.mDrs.mFocus       = 1;
		menu.mDrs.mCursorIndex = -1;
	} else {
		menu.mAtc.mFocus       = 1;
		menu.mAtc.mCursorIndex = -1;
		menu.mDrs.mFocus       = 0;
	}
	fn_8001E904((CSound*)&lbl_8025C400.mSound, 0x86, 255);
}

static inline void UpdateHelpFade(XObjChrMenu& menu, u32 frames)
{
#if defined(VERSION_PAL)
	const f32 fadeIn  = 1.0f / (0.18f * FRAME_RATE);
	const f32 fadeOut = 1.0f / (0.25f * FRAME_RATE);
#else
	const f32 fadeIn  = 0.09259259f;
	const f32 fadeOut = 0.06666667f;
#endif
	const bool open = menu.mAtc.mOpen > 0 || menu.mDrs.mOpen > 0;
	if (open) {
		if (!(menu.mHelpFade < 1.0f))
			return;
		if (menu.mAtc.mMenuType != 3 || menu.mSel >= 0) {
			menu.mHelpFade += fadeIn * frames;
			if (menu.mHelpFade >= 1.0f)
				menu.mHelpFade = 1.0f;
			return;
		}
	} else if ((menu.mAtc.mOpen >= 0 && menu.mDrs.mOpen >= 0) || !(menu.mHelpFade > 0.0f)) {
		return;
	}

	menu.mHelpFade -= fadeOut * frames;
	if (menu.mHelpFade <= 0.0f)
		menu.mHelpFade = 0.0f;
}

/**
 * @note Address: 0x80097B50
 * @note Size: 0x6B4
 */
extern "C" void fn_80097B50(XObjChrMenu* menu, u32 frames)
{
	CGame& game       = lbl_8025C400;
	const BOOL usePad = game._5D080 == NULL;
	if ((RingCanTakeFocus(menu->mAtc) || RingCanTakeFocus(menu->mDrs)) && usePad) {
		CPad pad(0);
		if (menu->mAtc.mMenuType == 3) {
			const u32 direction = pad.mPad->mDirButton & (PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT);
			if (direction == PAD_BUTTON_UP && (menu->mSel < 0 || menu->mSel == 1))
				SetRingFocus(*menu, 0);
			else if (direction == PAD_BUTTON_DOWN && menu->mSel <= 0)
				SetRingFocus(*menu, 1);
		} else if (pad.mPad->mTrigger & (PAD_BUTTON_X | PAD_TRIGGER_L | PAD_TRIGGER_R)) {
			SetRingFocus(*menu, (menu->mSel + 1) % 2);
		}
	}

	const f32 headTurn           = (RingCanTakeFocus(menu->mAtc) && RingCanTakeFocus(menu->mDrs)) ? NAN : -1.52f;
	menu->mAtc.mHeadTurnOverride = headTurn;
	menu->mDrs.mHeadTurnOverride = headTurn;

	OctaMenu* focused = menu->mSel == 0 ? static_cast<OctaMenu*>(&menu->mAtc) : static_cast<OctaMenu*>(&menu->mDrs);
	s32 result        = fn_8009B9E0(focused, usePad);
	if (menu->mAtc.mOpen > 0) {
		if (!(game.mStatus.mFlags & 0x100ULL))
			game.mPlayer->SetRotateY(game._E5DEC[1] + PI, DEG2RAD * 8.0f);
		if (game._5D080 == NULL && (game.mPadOne[0].mTrigger & PAD_BUTTON_B))
			result = -1;
	}
	if (result != 0)
		fn_80097284(menu, result);

	fn_8009B11C(&menu->mAtc, frames);
	fn_8009B11C(&menu->mDrs, frames);
	if (menu->IsOpen()) {
		UpdateHelpFade(*menu, frames);
	} else if (game.mStatus.mFlags & 0x400ULL) {
		game.mStatus.mFlags &= ~0x400ULL;
		reinterpret_cast<XPad*>(game.mPlayer->mPad)->Update(0);
	}
}
