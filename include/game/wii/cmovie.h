#ifndef _GAME_WII_CMOVIE_H
#define _GAME_WII_CMOVIE_H

// the empty destructors stay in the classes: Wii retail emits them as weak copies outside the classes' own files

#include "types.h"
#include "game/wii/THPSimple.h"

// plays one THP movie through the THPSimple player. the class name is RTTI, the methods and
// CGame holds one, the vtable and dtor live with it

// mState steps, errors get stored as plain negative numbers
enum {
	CMOVIE_STATE_IDLE,
	CMOVIE_STATE_OPEN,
	CMOVIE_STATE_INFO,
	CMOVIE_STATE_PRELOAD,
	CMOVIE_STATE_READY,
	CMOVIE_STATE_START,
	CMOVIE_STATE_PLAY,
};

class CMovie {
public:
	u32 mState;              // _00, unsigned, so the negative errors pass every >= START check, oops
	char mPath[0x80];        // _04
	BOOL mLoop;              // _84
	f32 mVolume;             // _88, the Start volume scaled to 0..127, fed to THPSimpleSetVolume
	BOOL mAlpha;             // _8C, keep the movie's alpha when drawing
	THPVideoInfo mVideoInfo; // _90
	THPAudioInfo mAudioInfo; // _9C
	void* mBuffer;           // _AC
	s32 mFrame;              // _B0
	s32 mLastFrame;          // _B4
	                         // _B8 vtable

	virtual ~CMovie() { } // _08

	void EndDraw();
	s32 BeginDraw();
	void Draw(f32 x, f32 y, f32 z, f32 w, f32 h);
	s32 DrawFrame(f32 x, f32 y, f32 z, f32 w, f32 h);
	s32 Update();
	void Stop();
	void Start(const char* path, f32 volume, BOOL loop, s32 alpha, BOOL sound); // alpha is a long in the Wii symbol
	void Init();
};
STATIC_ASSERT(sizeof(CMovie) == 0xBC);

#endif
