#include "game/cgame.h"
#include "game/cmovie.h"
#include "game/cthread.h"
#include <math.h>

extern "C" {
void* UpdateMovie(void* game);
extern CThread gMovieUpdateThread;
extern u8 gMovieUpdateThreadStack[0x1000];
}

extern "C" void StopGameMovie(CGame* game)
{
	reinterpret_cast<CMovie*>(game->mMovie)->Stop();
}

extern "C" void StartGameMovie(CGame* game, const char* path, BOOL loop, u32 flags)
{
	const u32 movieWithAlpha = 1;
	game->mMovieFlags        = flags;

	CMovie* movie = reinterpret_cast<CMovie*>(game->mMovie);
	movie->Start(path, loop, (flags & movieWithAlpha) != 0, TRUE);
	game->mMovieRect[0] = game->mMovieRect[1] = game->mMovieRect[2] = game->mMovieRect[3] = NAN;

	gMovieUpdateThread.mStack     = gMovieUpdateThreadStack;
	gMovieUpdateThread.mStackSize = sizeof(gMovieUpdateThreadStack);
	OSCreateThread(&gMovieUpdateThread.mThread, UpdateMovie, game, gMovieUpdateThreadStack + sizeof(gMovieUpdateThreadStack),
	               sizeof(gMovieUpdateThreadStack), 16, OS_THREAD_ATTR_DETACH);
	OSResumeThread(&gMovieUpdateThread.mThread);
}
