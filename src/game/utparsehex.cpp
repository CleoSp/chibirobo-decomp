#include "game/hsd_jobj.h"
#include "game/ut.h"

#include <string.h>

/**
 * @note Address: 0x80191310
 * @note Size: 0xC8
 */
// A zero length scans the whole string. Non-hex characters count toward the length but contribute no digit.
extern "C" u32 ParseHexDigits(const char* text, s32 length)
{
	u32 value = 0;
	if (length == 0) {
		length = strlen(text);
	}
	for (s32 i = 0; i < length; ++i) {
		if (*text >= '0' && *text <= '9') {
			value = value * 16 + (*text - '0');
		} else if (*text >= 'A' && *text <= 'F') {
			value = value * 16 + (*text - 'A' + 10);
		} else if (*text >= 'a' && *text <= 'f') {
			value = value * 16 + (*text - 'a' + 10);
		}
		++text;
	}
	return value;
}
