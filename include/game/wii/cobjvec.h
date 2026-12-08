#ifndef _GAME_WII_COBJVEC_H
#define _GAME_WII_COBJVEC_H

#include "types.h"
#include "revolution/mtx.h"
#include "game/wii/ut.h"

// a value with a target and a per frame speed to step it there. same role as the GameCube's
// CObjVec in game/cobj.h, but the value is a TVec member here, not a CVec base, so the class
// has no vtable of its own
class CObjVec {
public:
	TVec mValue;  // _00
	CVec mTarget; // _10
	CVec mSpeed;  // _20

	BOOL Step(f32 frames); // 0x802A7FB4
	bool IsMoving() const;

	// puts it at a value with nowhere to go
	void Reset(f32 x, f32 y, f32 z)
	{
		mValue.x  = x;
		mValue.y  = y;
		mValue.z  = z;
		mTarget.x = x;
		mTarget.y = y;
		mTarget.z = z;
		mSpeed.x  = 0.0f;
		mSpeed.y  = 0.0f;
		mSpeed.z  = 0.0f;
	}
	void Reset(const Vec& v) { Reset(v.x, v.y, v.z); }
	void SetTarget(f32 x, f32 y, f32 z)
	{
		mTarget.x = x;
		mTarget.y = y;
		mTarget.z = z;
	}
	void SetTarget(const Vec& v) { SetTarget(v.x, v.y, v.z); }
	// puts it at a value with its target there too, the speed stays
	void SetNow(const Vec& v)
	{
		mValue.Set(v);
		SetTarget(v);
	}
};
STATIC_ASSERT(sizeof(CObjVec) == 0x30);

#endif
