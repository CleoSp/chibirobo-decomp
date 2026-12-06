#ifndef _GAME_POINTPTCL_H
#define _GAME_POINTPTCL_H

#include "types.h"

enum PointParticleType {
	POINT_PARTICLE_EXPERIENCE = 0,
	POINT_PARTICLE_LEVEL      = 1,
	POINT_PARTICLE_MONEY      = 2,
	POINT_PARTICLE_SCRAP      = 3,
};

class XObjChr;

struct PointParticle {
	s32 mState;
	u8 _04[0x20];
};
STATIC_ASSERT(sizeof(PointParticle) == 0x24);

struct PointPtcl {
	u8 _00[0x8];
	s32 mType;
	s32 mState;
	s32 mAmount;
	u8 _14[0x54];
	u32 mPrimaryColor;
	u32 mSecondaryColor;
	u8 _70[0x4];
	s32 mPending;
	s32 mParticleCount;
	PointParticle mParticles[40];
};
STATIC_ASSERT(sizeof(PointPtcl) == 0x61C);

extern "C" {
void StartPointParticles(PointPtcl* effect, s32 type, s32 amount);
void SpawnPlayerPointParticles(XObjChr* player, s32 type, s32 value);
}

#endif
