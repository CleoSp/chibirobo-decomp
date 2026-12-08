#include "game/gmath.h"
#include "game/wii/cgame.h"
#include "rel/wii/module.h"
#include <math.h>
#include <stdlib.h>

extern s32 gScreenSafeLeft;
extern s32 gScreenSafeRight;
extern s32 gScreenSafeTop;
extern s32 gScreenSafeBottom;

extern "C" s32 Stage33_Update(s32 arg)
{
	return 1;
}

extern "C" s32 Stage33_NoOpSlot4(s32 arg)
{
	return 1;
}

extern "C" s32 Stage33_NoOpSlot5(s32 arg)
{
	return 1;
}

extern "C" s32 Stage33_Cmd0(s32 cmd, s32 count, s32* args)
{
	XObj* player = gGame.mXObjs.mPools[2].First();
	if (player->mStatus.mFlags & 1) {
		player->GetAnimId();
	}
	return 0;
}

extern "C" s32 Stage33_CmdNop(s32 cmd, s32 count, s32* args)
{
	return 0;
}

extern "C" StageHook Stage33_Hooks[7] = {
	NULL, Stage33_Update, NULL, NULL, Stage33_NoOpSlot4, Stage33_NoOpSlot5, NULL,
};

extern "C" StageCommand Stage33_Commands[2] = {
	Stage33_Cmd0,
	Stage33_CmdNop,
};

namespace r33 {

class Laser {
public:
	struct Point {
		f32 x;
		f32 y;
	};

	Point mPos[20]; // _00
	f32 mVx;        // _A0
	f32 mVy;        // _A4
	u32 mColor;     // _A8

	Laser();
	virtual ~Laser() { }
};
STATIC_ASSERT(sizeof(Laser) == 0xB0);

Laser::Laser()
{
	mPos[0].x = (f32)(gScreenSafeLeft + rand() % (gScreenSafeRight - gScreenSafeLeft));
	mPos[0].y = (f32)(gScreenSafeTop + rand() % (gScreenSafeBottom - gScreenSafeTop));
	f32 angle = DEG2RAD * (rand() % 360);
	mVx       = 6.0f * (f32)sin(angle);
	mVy       = 6.0f * (f32)cos(angle);
	u8 r      = (rand() & 0xBF) + 0x40;
	u8 g      = (rand() & 0xBF) + 0x40;
	u8 b      = (rand() & 0xBF) + 0x40;
	mColor    = ((u32)r << 24) | ((u32)g << 16) | ((u32)b << 8);
	for (s32 i = 1; i < 20; i++) {
		mPos[i].x = mPos[0].x;
		mPos[i].y = mPos[0].y;
	}
}

static Laser sLasers[20];

} // namespace r33
