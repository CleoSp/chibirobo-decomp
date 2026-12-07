#include "game/hsd_jobj.h"
#include "game/cgame.h"
#include "game/cgs.h"
#include "game/globals.h"
#include "game/ut.h"
#include "game/progressive.h"

static inline void DrawScanModeConfirmation(u32 color, bool alternate)
{
#if defined(VERSION_PAL)
	const s32 first     = alternate ? 0x112 : 0x10f;
	const char* lines[] = { GetLocalizedInterfaceText(first), GetLocalizedInterfaceText(first + 1), NULL };
#elif defined(VERSION_JP)
	const char* lines[]
	    = { GetLocalizedInterfaceText(3), GetLocalizedInterfaceText(alternate ? 5 : 4), GetLocalizedInterfaceText(6), NULL };
#else
	const s32 first = alternate ? 6 : 3;
	const char* lines[]
	    = { GetLocalizedInterfaceText(first), GetLocalizedInterfaceText(first + 1), GetLocalizedInterfaceText(first + 2), NULL };
#endif
	s32 count = 0;
	for (const char* const* line = lines; *line; ++line)
		++count;
	f32 height = 24.0f * count;
	f32 top    = 224.0f - height / 2.0f;
	for (s32 i = 0; i < count; ++i) {
		f32 width = fn_801968BC((CGs*)lbl_8025C400.mGs, lines[i], TRUE, 24.0f);
		fn_80196610(&lbl_8025C400, color, lines[i], 320.0f - width / 2.0f, 24.0f * i + top, 0.0f, 24.0f, 24.0f);
	}
}

/**
 * @note Address: 0x8001BCFC
 * @note Size: 0x5C8
 */
extern "C" void DrawScanModePrompt()
{
	if (!gVideoModePrompt.mStep)
		return;
	fn_80199AB0((CGs*)lbl_8025C400.mGs, 0, 0);
	fn_8019B648(((CGs*)lbl_8025C400.mGs)->mCurRenderMode, TRUE);
	fn_8019B5D0(((CGs*)lbl_8025C400.mGs)->mCurRenderMode, FALSE);
	fn_8019B504(((CGs*)lbl_8025C400.mGs)->mCurRenderMode, 4, 0, 0, 3, 255);
	fn_8019B56C(((CGs*)lbl_8025C400.mGs)->mCurRenderMode, 1, 4, 5, 15);
	fn_8019B464(((CGs*)lbl_8025C400.mGs)->mCurRenderMode, 0, 7, 0);
	fn_8019AFA0(((CGs*)lbl_8025C400.mGs)->mCurTevStage, 0);
	s32 alpha = (s32)(255.0f * gVideoModePrompt.mAlpha);
	u32 color = 0xffffff00 | (u8)alpha; // white text at the prompt's alpha
	switch (gVideoModePrompt.mStep) {
	case 1: // the question and its fade-out
	case 10: {
#if defined(VERSION_PAL)
		const char* lines[]  = { GetLocalizedInterfaceText(0x107),
			                     GetLocalizedInterfaceText(0x108),
			                     GetLocalizedInterfaceText(0x109),
			                     "",
			                     GetLocalizedInterfaceText(0x10a),
			                     GetLocalizedInterfaceText(0x10b),
			                     GetLocalizedInterfaceText(0x10c),
			                     GetLocalizedInterfaceText(0x10d),
			                     "",
			                     "",
			                     NULL };
		const s32 choiceText = 0x10e;
#else
		const char* lines[]  = { GetLocalizedInterfaceText(0), GetLocalizedInterfaceText(1), "", "", NULL };
		const s32 choiceText = 2;
#endif
		s32 count = 0;
		for (const char* const* line = lines; *line; ++line)
			++count;
		f32 height = 24.0f * count;
		f32 top    = 224.0f - height / 2.0f;
		for (s32 i = 0; i < count; ++i) {
			f32 width = fn_801968BC((CGs*)lbl_8025C400.mGs, lines[i], TRUE, 24.0f);
			fn_80196610(&lbl_8025C400, color, lines[i], 320.0f - width / 2.0f, 24.0f * i + top, 0.0f, 24.0f, 24.0f);
		}
		const char* format  = GetLocalizedInterfaceText(choiceText);
		const s32 selected  = gVideoModePrompt.mUseStandardMode;
		const char* yes     = selected == 0 ? "\\B404040" : "\\B000000";
		const char* no      = selected == 1 ? "\\B404040" : "\\B000000";
		const u8 yesAlpha   = selected == 0 ? alpha : 0;
		const u8 noAlpha    = selected == 1 ? alpha : 0;
		const char* choices = fn_801911B4(format, yes, yesAlpha, "\\B00000000", no, noAlpha, "\\B00000000");
		f32 width           = fn_801968BC((CGs*)lbl_8025C400.mGs, choices, TRUE, 24.0f);

		const f32 y = 24.0f * (count - 1) + (224.0f - (24.0f * count) / 2.0f);
		fn_80196610(&lbl_8025C400, color, choices, 320.0f - width / 2.0f, y, 0.0f, 24.0f, 24.0f, yes, no);
		break;
	}
	case 4: // the "did it work" confirmation
	case 40: {
		if (gVideoModePrompt.mUseStandardMode == 0)
			DrawScanModeConfirmation(color, false);
		else
			DrawScanModeConfirmation(color, true);
		break;
	}
	}
	fn_8019AFA0(((CGs*)lbl_8025C400.mGs)->mCurTevStage, 4);
}
