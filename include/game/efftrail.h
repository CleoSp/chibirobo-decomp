#ifndef _GAME_EFFTRAIL_H
#define _GAME_EFFTRAIL_H

#include "types.h"
#include "Version.h"

// one point of a spiral trail
struct EffTrailPoint {
	f32 mX;      // _00
	f32 mY;      // _04
	f32 mZ;      // _08
	f32 mAmount; // _0C, fades to 0
	u32 mColor;  // _10
	f32 mPhase;  // _14
};
STATIC_ASSERT(sizeof(EffTrailPoint) == 0x18);

// two spirals rising off chibi robo, the newest point first
struct EffTrail {
	BOOL mActive;                // _00
	EffTrailPoint mPoint[2][10]; // _04
};
STATIC_ASSERT(sizeof(EffTrail) == 0x1E4);

struct PlayerTrailState {
	EffTrail mTrail;
	f32 mYaw;
	f32 mPreviousYaw;
	f32 mTurn;
	f32 mPreviousTurn;
	f32 mAccumulatedTurn;
};
STATIC_ASSERT(sizeof(PlayerTrailState) == 0x1F8);

#if defined(VERSION_JP)
extern "C" PlayerTrailState lbl_8035A62C;
#else
extern "C" PlayerTrailState lbl_8037C040;
#endif

inline PlayerTrailState& GetPlayerTrailState()
{
#if defined(VERSION_JP)
	return lbl_8035A62C;
#else
	return lbl_8037C040;
#endif
}

class CVec;
extern "C" void DrawSpiralTrail(EffTrail* trail, const CVec& origin);
extern "C" void fn_800940A4(EffTrail* trail, u32 frames);

#endif
