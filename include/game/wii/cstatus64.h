#ifndef _GAME_WII_CSTATUS64_H
#define _GAME_WII_CSTATUS64_H

#include "types.h"

class CBitStatus64 {
public:
	CBitStatus64() { mFlags = 0; }

	u64 mFlags;
	// _08 vtable

	virtual ~CBitStatus64() { } // _08

	// any of the mask's bits set, as the GameCube CStatus::Check; the ternary is what leaves retail's
	// srawi of the compared 0 behind (0x800505DC)
	bool Check(u64 mask) const { return (mFlags & mask) ? true : false; }
};
STATIC_ASSERT(sizeof(CBitStatus64) == 0x10);

class CStatus64 : public CBitStatus64 {
public:
	virtual ~CStatus64() { }
};
typedef char CStatus64_size_check[sizeof(CStatus64) == 0x10 ? 1 : -1];

#endif
