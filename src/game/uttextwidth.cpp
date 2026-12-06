#include "game/hsd_jobj.h"
#include "game/ut.h"

extern "C" {
extern const u8* sHalfWidthCharacters;
extern const char* sFullWidthCharacters;
extern char sFullWidthTextBuffer[];
}

extern "C" char* ConvertHalfWidthToFullWidthSJIS(const char* src, char* dst)
{
	u8* out      = (u8*)(dst != NULL ? dst : sFullWidthTextBuffer);
	const u8* in = (const u8*)src;
	while (*in != 0) {
		*out = *in;
		for (int i = 0; sHalfWidthCharacters[i] != '\0'; i++) {
			if (*in == sHalfWidthCharacters[i]) {
				*out   = sFullWidthCharacters[i * 2];
				*++out = sFullWidthCharacters[i * 2 + 1];
				break;
			}
		}
		in++;
		*++out = 0;
	}
	return dst != NULL ? dst : sFullWidthTextBuffer;
}
