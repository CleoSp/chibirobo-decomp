#include "Version.h"
#include "game/cmovie.h"
#include "game/cgame.h"
#include "Dolphin/os.h"
#include "Dolphin/vi.h"

extern "C" {
extern const char sGameSourceFile[]; // "game.cpp"
extern const char lbl_801FDA8C[];
extern const char lbl_8020FC30[]; // "UpdateMovie"
char* fn_801911B4(const char* format, ...);
}

// the panic's game.cpp line
#if defined(VERSION_JP)
static const s32 kUpdateMovieLine = 3780;
#elif defined(VERSION_PAL)
static const s32 kUpdateMovieLine = 3917;
#else
static const s32 kUpdateMovieLine = 3832;
#endif

/**
 * @note Address: 0x8000AC64
 * @note Size: 0xD0
 */
// the movie thread, updates the movie once a retrace until it stops
extern "C" void* UpdateMovie(void* game)
{
	u32 retrace   = VIGetRetraceCount();
	CMovie* movie = (CMovie*)((CGame*)game)->mMovie;
	do {
		while (retrace == VIGetRetraceCount())
			VIWaitForRetrace();
		retrace = VIGetRetraceCount();
		if (movie->mState != CMOVIE_STATE_IDLE) {
			s32 result = movie->Update();
			if (result < 0) {
				movie->Stop();
				OSPanic(sGameSourceFile, kUpdateMovieLine, "%s%s", fn_801911B4(lbl_801FDA8C, result), lbl_8020FC30);
			}
		}
	} while (movie->mState != CMOVIE_STATE_IDLE);
	return NULL;
}
