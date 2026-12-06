#include "game/evt.h"
#include "game/hsd_jobj.h"
#include "game/cgame.h"
#include "game/ut.h"
#include "game/msg.h"
#include <stdio.h>
#include <string.h>

struct MessageFormatBuffers {
	char format[128];
	char text[128];
};

extern "C" void CMsgData_Format(u8* output, u8* input, MsgFormatArgs* args)
{
#if !defined(VERSION_JP)
	const u8 japaneseLanguage = 6;
#endif
	u8* src = input;
	u8* dst = output;
	MessageFormatBuffers buffers;
	BOOL done = FALSE;
	while (!done) {
		switch (*src) {
		case MSG_CODE_END:
			*dst = 0;
			done = TRUE;
			break;
		case MSG_CODE_FORMAT: { // z requests full-width text, and an apostrophe groups digits.
			char* out = buffers.format;
			bool wide = false;
#if !defined(VERSION_JP)
			bool grouped = false;
#endif
			++src;
			for (;;) {
				if (*src == MSG_CODE_FORMAT)
					break;
				if (*src == 'z') {
					wide = true;
					++src;
					continue;
				}
#if !defined(VERSION_JP)
				if (*src == '\'') {
					grouped = true;
					++src;
					continue;
				}
#endif
				*out++ = *src++;
			}
			*out = 0;
			++src;

#if defined(VERSION_JP)
			if (wide) {
				sprintf(buffers.text, buffers.format, args->values[--args->count]);
				strcpy((char*)dst, ConvertHalfWidthToFullWidthSJIS(buffers.text, NULL));
			} else {
				sprintf((char*)dst, buffers.format, args->values[--args->count]);
			}
#else
			sprintf(buffers.text, buffers.format, args->values[--args->count]);
			if (grouped) {
				char separator = ',';
#if defined(VERSION_PAL)
				switch (lbl_8025C400.mLanguage) {
				case 1:
				case 2:
				case 3:
					separator = ' ';
					break;
				case 4:
					separator = '.';
					break;
				case 0:
				default:
					separator = ',';
					break;
				}
#endif
				s32 len = strlen(buffers.text);
#if defined(VERSION_PAL)
				u8 lang = lbl_8025C400.mLanguage;
#endif
				s32 i, count;
				for (i = 0, count = 0; i < len; ++i, ++count) {
					buffers.format[count] = buffers.text[(len - 1) - i];
					if ((i + 1) % 3 == 0 && i + 1 < len) {
#if defined(VERSION_PAL)
						if ((lang == 1 || lang == 3 || lang == 4) && len < 5) // four digits stay ungrouped there
							continue;
#endif
						buffers.format[++count] = separator; // every third digit
					}
					buffers.format[count + 1] = 0;
				}
				// When the formatted value is empty, retail reverses the format string left in the scratch buffer.
				count = strlen(buffers.format);
				for (i = 0; i < count; ++i)
					buffers.text[i] = buffers.format[(count - 1) - i];
				buffers.text[count] = 0;
				strcpy((char*)dst, buffers.text);
			}
			if (wide && lbl_8025C400.mLanguage == japaneseLanguage)
				strcpy((char*)dst, ConvertHalfWidthToFullWidthSJIS(buffers.text, NULL));
			else
				strcpy((char*)dst, buffers.text);
#endif
			dst += strlen((char*)dst);
			break;
		}
		case MSG_CODE_NEWLINE:
		case MSG_CODE_NEWLINE_VT:
		case MSG_CODE_STAY:
			*dst++ = *src++;
			break;
		case MSG_CODE_SPEED:
		case MSG_CODE_WAIT:
		case MSG_CODE_VOICE:
		case MSG_CODE_SIZE:
		case MSG_CODE_COLOR:
		case MSG_CODE_LAYOUT:
		case MSG_CODE_ICON:
		case MSG_CODE_CENTER:
			for (int i = 0; i < 2; ++i) {
				*dst++ = *src++;
			}
			break;
		case MSG_CODE_ROTATE:
		case MSG_CODE_QUESTION:
			for (int i = 0; i < 3; ++i) {
				*dst++ = *src++;
			}
			break;
		case MSG_CODE_SCALE:
			for (int i = 0; i < 5; ++i) {
				*dst++ = *src++;
			}
			break;
		case MSG_CODE_SHAKE:
		case MSG_CODE_NUM_INPUT:
			for (int i = 0; i < 4; ++i) {
				*dst++ = *src++;
			}
			break;
		case MSG_CODE_DEFAULT:
			for (int i = 0; i < 6; ++i) {
				*dst++ = *src++;
			}
			break;
		case MSG_CODE_ANIM:
			for (int i = 0; i < 8; ++i) {
				*dst++ = *src++;
			}
			break;
		case MSG_CODE_SFX:
			for (int i = 0; i < 6; ++i) {
				*dst++ = *src++;
			}
			if (dst[-1] == MSG_SFX_FADE_OUT || dst[-1] == MSG_SFX_FADE_IN) {
				for (int i = 0; i < 2; ++i) {
					*dst++ = *src++;
				}
			} else if (dst[-1] == MSG_SFX_FADE) {
				for (int i = 0; i < 3; ++i) {
					*dst++ = *src++;
				}
			}
			break;
		case MSG_CODE_RGBA:
			for (int i = 0; i < 5; ++i) {
				*dst++ = *src++;
			}
			break;
		default: {
#if defined(VERSION_JP)
			const bool useShiftJis = true;
#else
			const bool useShiftJis = lbl_8025C400.mLanguage == japaneseLanguage;
#endif
			if (useShiftJis) {
				const unsigned int byte = *src;
				u8 lead                 = FALSE;
				if ((byte >= 0x81 && byte <= 0x9F) || (byte >= 0xE0 && byte <= 0xFC))
					lead = TRUE;
				if (lead) {
					for (int i = 0; i < 2; ++i) {
						*dst++ = *src++;
					}
					break;
				}
			}
			if (*src == '$') { // '$' becomes '"' ('/' in Japan)
				++src;
#if defined(VERSION_JP)
				*dst++ = '/';
#else
				*dst++ = '"';
#endif
			} else {
				*dst++ = *src++;
			}
			break;
		}
		}
	}
}
