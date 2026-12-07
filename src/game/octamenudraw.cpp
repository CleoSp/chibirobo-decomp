#include "game/ccamera.h"
#include "game/cfont.h"
#include "game/cgame.h"
#include "game/cgs.h"
#include "game/gmath.h"
#include "game/xchr.h"
#include <string.h>

extern "C" {
#if defined(VERSION_JP)
extern f32 lbl_8035A824[8];
extern f32 lbl_8035A844[8];
extern const f32 lbl_80227134[4];
extern const f32 lbl_80227144[4];
#else
extern f32 lbl_8037C238[8];
extern f32 lbl_8037C258[8];
extern const f32 lbl_80227ACC[4];
extern const f32 lbl_80227ADC[4];
#endif
}

struct RingPosition {
	f32 x;
	f32 y;
};

static const f32 RING_PI = 2.0f * HALF_PI;

static inline RingPosition GetSlotPosition(const OctaMenu& menu, RingPosition center, f32 x, f32 y, f32 scale, f32 itemWidth, s32 index)
{
	if (menu.mMenuType == 3) {
		RingPosition result = { center.x + 68.0f * (scale * x), center.y + 68.0f * (scale * y) };
		return result;
	}

	const f32 radius    = 60.0f + 20.0f * menu.mItems[index].mIconScale;
	RingPosition result = {
		center.x + menu.mVisibility * (radius * (scale * x)),
		10.0f + (center.y + menu.mVisibility * (radius * (scale * y)) - (0.5f * itemWidth) * 0.5f),
	};
	return result;
}

static inline CTexObj GetRingTexture(CTpl& tpl, s32 index)
{
	TPLPalette* palette = (TPLPalette*)tpl.mBuffer;
	return tpl.mTex.Init(&palette->descriptorArray[index], 0);
}

static inline void DrawRingIcon(CGs* gs, CTexObj& texture, RingPosition position, f32 width, f32 height, u32 color)
{
	fn_80197800(gs, &texture, color, color, color, color, position.x, position.y, 0.0f, width, height, 0.0f, 0.0f, 0.0f);
}

static inline void DrawCarouselFrame(CGs* gs, const OctaMenu& menu, RingPosition center, const f32* directionY, f32 scale,
                                     const f32* heights)
{
	const s32 first      = menu.mScrollStart;
	const s32 last       = (first + 6) % 7;
	const f32 size       = menu.mItems[first].mIconScale * (f32)sin(HALF_PI * menu.mVisibility);
	const f32 radius     = 60.0f + 20.0f * size;
	const f32 top        = center.y + radius * (scale * directionY[first]);
	const f32 bottom     = center.y + radius * (scale * directionY[last]);
	const f32 padding    = 0.7f * (size * heights[first]);
	const f32 left       = center.x + (-3.0f * scale) * radius - padding;
	const f32 right      = center.x + (3.0f * scale) * radius + padding;
	const f32 outerLeft  = left - 2.0f * padding;
	const f32 outerRight = right + 2.0f * padding;
	const f32 upperY     = top - padding;
	const f32 lowerY     = top + padding;
	const u32 shade      = (u32)(128.0f * menu.mVisibility);

	PrimVertex panels[3][4] = {
		{ { { outerLeft, upperY, 0.0f }, 0 },
		  { { left, upperY, 0.0f }, shade },
		  { { left, lowerY, 0.0f }, shade },
		  { { outerLeft, lowerY, 0.0f }, 0 } },
		{ { { left, upperY, 0.0f }, shade },
		  { { right, upperY, 0.0f }, shade },
		  { { right, lowerY, 0.0f }, shade },
		  { { left, lowerY, 0.0f }, shade } },
		{ { { right, upperY, 0.0f }, shade },
		  { { outerRight, upperY, 0.0f }, 0 },
		  { { outerRight, lowerY, 0.0f }, 0 },
		  { { right, lowerY, 0.0f }, shade } },
	};

	fn_801988EC(gs, GX_TRIANGLEFAN, gs->mCamera->mViewMtx, panels[0], 4);
	fn_801988EC(gs, GX_TRIANGLEFAN, gs->mCamera->mViewMtx, panels[1], 4);
	fn_801988EC(gs, GX_TRIANGLEFAN, gs->mCamera->mViewMtx, panels[2], 4);

	const u32 bright    = 0xFFFFFF00 | (u32)(255.0f * menu.mVisibility);
	const u32 clear     = 0xFFFFFF00;
	const f32 bottomTop = bottom - padding;
	const f32 bottomEnd = bottom + padding;
	fn_801992BC(gs, NULL, left, upperY, 0.0f, bright, right, bottomTop, 0.0f, bright);
	fn_801992BC(gs, NULL, outerLeft, upperY, 0.0f, clear, left, bottomTop, 0.0f, bright);
	fn_801992BC(gs, NULL, right, upperY, 0.0f, bright, outerRight, bottomTop, 0.0f, clear);
	fn_801992BC(gs, NULL, left, lowerY, 0.0f, bright, right, bottomEnd, 0.0f, bright);
	fn_801992BC(gs, NULL, outerLeft, lowerY, 0.0f, clear, left, bottomEnd, 0.0f, bright);
	fn_801992BC(gs, NULL, right, lowerY, 0.0f, bright, outerRight, bottomEnd, 0.0f, clear);
}

/**
 * @note Address: 0x80099224
 * @note Size: 0x1DB0
 */
extern "C" void fn_80099224(OctaMenu* menu)
{
	if (!(menu->mVisibility > 0.0f))
		return;

	CGame& game = lbl_8025C400;
	CGs* gs     = (CGs*)game.mGs;
	CTpl& tpl   = *(CTpl*)game.mTpl;
	RingPosition center;
	if (game.mStatus.mFlags & 0x100ULL) {
		center.x = 320.0f;
		center.y = 276.0f;
	} else if (menu->mMenuType == 3) {
		center.x = 320.0f;
		center.y = 228.0f;
	} else {
		const Vec offset = { 0.0f, 8.8f, 0.0f };
		menu->mChr->vf10C(&offset, &center.x, &center.y, NULL, NULL);
	}

	const f32 visibility = menu->mVisibility;
	f32 directionX[8];
	f32 directionY[8];
	f32 scale;
	if (menu->mMenuType == 3) {
		static const f32 carouselX[8] = { -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
		static const f32 carouselY[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		for (s32 i = 0; i < 8; ++i) {
			s32 slot = i - menu->mScrollStart;
			if (slot < 0)
				slot += 7;
			OctaMenuItem& item = menu->mItems[i];
			item.mScrollTarget = menu->mVisibility * carouselX[slot];
			directionY[i]      = menu->mScrollY + carouselY[slot];
			if (menu->mVisibility < 1.0f) {
				item.mScrollPosition = item.mScrollTarget;
			} else {
				// Carry an item out of the visible end of the row before wrapping it.
				if (item.mScrollPosition < 0.0f && item.mScrollTarget == 3.0f)
					item.mScrollPosition = 4.0f;
				else if (item.mScrollPosition > 0.0f && item.mScrollTarget == -3.0f)
					item.mScrollPosition = -4.0f;
				f32 step = item.mScrollTarget - item.mScrollPosition;
				if (step > 1.0f) {
					step                 = 1.0f;
					item.mScrollPosition = item.mScrollTarget - 1.0f;
				}
				if (step < -1.0f) {
					step                 = -1.0f;
					item.mScrollPosition = item.mScrollTarget + 1.0f;
				}
				item.mScrollPosition += 0.4f * step;
			}
			directionX[i] = item.mScrollPosition;
		}
		scale = 1.1f;
	} else if (menu->mMenuType == 0) {
		static const f32 squareX[8] = { -1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, -1.0f, -1.0f };
		static const f32 squareY[8] = { -1.0f, -1.0f, -1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f };
		for (s32 i = 0; i < 8; ++i) {
			directionX[i] = squareX[i];
			directionY[i] = squareY[i];
		}
		scale = 1.1f;
	} else {
		for (s32 i = 0; i < 8; ++i) {
			const f32 angle = (HALF_PI * 0.5f) * (f32)(i - 1);
			directionX[i]   = (f32)sin(angle);
			directionY[i]   = -1.0f * (f32)cos(angle);
		}
		scale = 1.35f;
	}

#if defined(VERSION_JP)
	f32* const widths         = lbl_8035A824;
	f32* const heights        = lbl_8035A844;
	const f32* const outlineX = lbl_80227134;
	const f32* const outlineY = lbl_80227144;
#else
	f32* const widths         = lbl_8037C238;
	f32* const heights        = lbl_8037C258;
	const f32* const outlineX = lbl_80227ACC;
	const f32* const outlineY = lbl_80227ADC;
#endif
	for (s32 i = 0; i < 8; ++i) {
		CTexObj texture  = GetRingTexture(tpl, menu->GetItemIconTextureIndex(i));
		const u16 width  = GXGetTexObjWidth(&texture);
		const u16 height = GXGetTexObjHeight(&texture);
		widths[i]        = 100.0f;
		heights[i]       = 100.0f * ((f32)height / (f32)width);
	}

	const s32 itemCount = menu->mMenuType == 3 ? 7 : 8;
	fn_8019B56C(gs->mCurRenderMode, 1, 4, 5, 15);
	fn_8019B34C(gs->mCurRenderMode, 12, 5);
	fn_8019B464(gs->mCurRenderMode, TRUE, 7, FALSE);
	if (menu->mMenuType == 3)
		DrawCarouselFrame(gs, *menu, center, directionY, scale, heights);

	CTexObj iconFrame        = GetRingTexture(tpl, menu->GetItemIconTextureIndex(-1));
	const f32 circularOpen   = (2.0f * RING_PI / 3.0f) * visibility;
	const f32 carouselOpen   = HALF_PI * visibility;
	const f32 edgeCopyOffset = 7.0f * scale;
	for (s32 i = 0; i < itemCount; ++i) {
		OctaMenuItem& item    = menu->mItems[i];
		CTexObj icon          = GetRingTexture(tpl, menu->GetItemIconTextureIndex(i));
		const f32 iconScale   = 1.2f * (item.mIconScale * (f32)sin(menu->mMenuType == 3 ? carouselOpen : circularOpen));
		RingPosition position = GetSlotPosition(*menu, center, directionX[i], directionY[i], scale, widths[i], i);
		if (menu->mMenuType == 3) {
			s32 slot = i - menu->mScrollStart;
			if (slot < 0)
				slot += 7;
			if (slot == 3) {
				menu->mSelectionMarkerY = position.y;
				menu->mSelectionMarkerX = menu->mVisibility < 1.0f ? position.x : 320.0f;
			}
		} else if (menu->mFocus != 0) {
			const f32 slide    = (f32)sin(RING_PI * menu->_0C);
			const f32 distance = menu->mMenuType == 0 ? 80.0f : 100.0f;
			position.x += distance * (directionX[i] * slide);
			position.y += distance * (directionY[i] * slide);
		}

		const f32 track = item.mScrollPosition;
		f32 edgeFade    = 1.0f;
		if (track >= 3.02f)
			edgeFade = Abs(4.0f - track);
		else if (track <= -3.02f)
			edgeFade = Abs(4.0f + track);
		menu->GetItemColor(i);
		fn_8019B56C(gs->mCurRenderMode, 1, 4, 5, 15);
		const f32 iconFade   = menu->IsItemEquipped(i) ? 0.25f * edgeFade : edgeFade;
		const u32 frameColor = 0xFFFFFF00 | (u32)(255.0f * edgeFade);
		const u32 iconColor  = 0xFFFFFF00 | (u32)(255.0f * iconFade);
		const f32 width      = widths[i] * iconScale;
		const f32 height     = heights[i] * iconScale;
		fn_8019B464(gs->mCurRenderMode, TRUE, 7, TRUE);
		fn_8019B370(gs->mCurRenderMode, FALSE);
		fn_8019AFA0(gs->mCurTevStage, 0);
		DrawRingIcon(gs, iconFrame, position, width, height, frameColor);
		DrawRingIcon(gs, icon, position, width, height, iconColor);
		fn_8019AFA0(gs->mCurTevStage, 4);
		fn_8019B370(gs->mCurRenderMode, TRUE);

		if (i == menu->mCursorIndex) {
			fn_8019B56C(gs->mCurRenderMode, 1, 2, 4, 15);
			fn_8019B464(gs->mCurRenderMode, TRUE, 2, FALSE);
			f32 pulse = visibility * (0.2f * (f32)sin(RING_PI * menu->mPulsePhase) + 0.2f);
			if (pulse < 0.0f)
				pulse = 0.0f;
			const u32 highlight = 0xFFFFFF00 | (u32)(255.0f * pulse);
			fn_80197E90(gs, highlight, highlight, highlight, highlight, position.x, position.y, 0.0f, width, height, 0.0f, 0.0f, 0.0f);
			fn_8019B56C(gs->mCurRenderMode, 1, 4, 5, 15);
			fn_8019B464(gs->mCurRenderMode, TRUE, 7, FALSE);
		}

		if (menu->mMenuType == 3 && (track >= 3.02f || track <= -3.02f)) {
			const f32 radius = 60.0f + 20.0f * item.mIconScale;
			f32 wrapFade;
			if (track >= 3.02f) {
				wrapFade = Abs(track - 3.0f);
				position.x -= edgeCopyOffset * radius;
			} else {
				wrapFade = Abs(3.0f + track);
				position.x += edgeCopyOffset * radius;
			}
			menu->GetItemColor(i);
			fn_8019B56C(gs->mCurRenderMode, 1, 4, 5, 15);
			const u32 wrapColor = 0xFFFFFF00 | (u32)((255.0f * visibility) * wrapFade);
			fn_8019B464(gs->mCurRenderMode, TRUE, 7, FALSE);
			fn_8019AFA0(gs->mCurTevStage, 0);
			DrawRingIcon(gs, iconFrame, position, width, height, wrapColor);
			DrawRingIcon(gs, icon, position, width, height, wrapColor);
			fn_8019AFA0(gs->mCurTevStage, 4);
		}
	}

	fn_8019B360(gs->mCurRenderMode, 2);
	fn_8019B56C(gs->mCurRenderMode, 1, 4, 5, 15);
	fn_80199AB0(gs, 0, FALSE);
	fn_8019B464(gs->mCurRenderMode, FALSE, 7, FALSE);
	for (s32 i = 0; i < itemCount; ++i) {
		const f32 fade = menu->mItems[i].mLabelFade;
		if (fade == 0.0f)
			continue;

		const RingPosition position = GetSlotPosition(*menu, center, directionX[i], directionY[i], scale, widths[i], i);
		char label[128];
		strcpy(label, menu->GetItemLabel(i));
		fn_801968BC(gs, label, TRUE, 22.0f);
		const f32 labelY = position.y + 52.0f;
#if defined(VERSION_JP)
		const bool useJapanese = true;
		const f32 spacing      = 30.0f;
#else
		const bool useJapanese = game.mLanguage == 6;
		const f32 spacing      = 30.0f * 0.9f;
#endif
		fn_8019B464(gs->mCurRenderMode, TRUE, 7, TRUE);
		fn_8019AFA0(gs->mCurTevStage, 0);
		CTexObj labelFrame = GetRingTexture(tpl, menu->GetItemIconTextureIndex(-2));

		menu->mLabelGlyphCount = 0;
		const char* text       = label;
		for (s32 n = 0; n < (s32)ARRAY_SIZE(menu->mLabelGlyphs) && *text != 0; ++n) {
			menu->mLabelGlyphs[n].mText = text;
			++menu->mLabelGlyphCount;
			if (useJapanese && IsSjisLead(*text))
				++text;
			++text;
		}

		const f32 phasePi   = RING_PI * fade;
		const f32 phaseHalf = HALF_PI * fade;
		const u32 alpha     = (u32)(255.0f * fade);
		for (s32 n = 0; n < menu->mLabelGlyphCount; ++n) {
			const OctaMenuGlyph& glyph = menu->mLabelGlyphs[n];
			if (!useJapanese && strncmp(glyph.mText, " ", 1) == 0)
				continue;

			CFont font;
			s32 glyphWidth;
			CTexObj glyphTexture = *GetFontGlyphTexture(&font, glyph.mText, &glyphWidth);
			const f32 wobble     = 2.0f * (f32)sin(glyph.mWobblePhase);
			const f32 rotation   = -((10.0f * (f32)sin(0.7f * glyph.mRotationPhase)) * DEG2RAD);
			const f32 glyphScale = 0.2f * (f32)sin(phasePi) + (f32)sin(phaseHalf);
			const f32 frameX     = spacing * 0.5f + (position.x - ((f32)menu->mLabelGlyphCount * spacing) * 0.5f + (f32)n * spacing);
			const f32 frameY     = labelY + wobble;
			const u32 frameColor = 0xFFFFFF00 | alpha;
			const f32 frameSize  = 30.0f * glyphScale;
			fn_80197800(gs, &labelFrame, frameColor, frameColor, frameColor, frameColor, frameX, frameY, 1.0f, frameSize, frameSize, 0.0f,
			            -0.0f, rotation);

			const f32 glyphSize = 30.0f * (0.8f * glyphScale);
			const f32 adjust    = glyphSize - ((f32)glyphWidth / 24.0f) * glyphSize;
			for (s32 outline = 0; outline < 4; ++outline) {
				const f32 x = frameX + outlineX[outline] + adjust * 0.5f;
				const f32 y = wobble + (labelY + outlineY[outline]);
				fn_80197800(gs, &glyphTexture, alpha, alpha, alpha, alpha, x, y, 1.0f, glyphSize, glyphSize, 0.0f, -0.0f, rotation);
			}
			const u32 color = 0xFFFFFB00 | alpha;
			fn_80197800(gs, &glyphTexture, color, color, color, color, frameX + adjust * 0.5f, frameY, 1.0f, glyphSize, glyphSize, 0.0f,
			            -0.0f, rotation);
		}
		fn_8019AFA0(gs->mCurTevStage, 4);
	}
	fn_8019B464(gs->mCurRenderMode, TRUE, 3, FALSE);
}
