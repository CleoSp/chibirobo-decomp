#include "game/infopoint.h"
#include "game/cgame.h"

static inline void SetPointFlags(u8 value)
{
	InfoPointPool* pool          = &lbl_80366E58;
	InfoPoint* point1            = &pool->mHappyPointCounter;
	InfoPoint* point0            = &pool->mMoneyCounter;
	InfoPoint* point2            = &pool->mScrapCounter;
	point1->mSuppressIdleDisplay = value;
	point0->mSuppressIdleDisplay = value;
	point2->mSuppressIdleDisplay = value;
}

/**
 * @note Address: 0x80068B48
 * @note Size: 0x28
 */
extern "C" void fn_80068B48(void*)
{
	SetPointFlags(0);
}

/**
 * @note Address: 0x80068B70
 * @note Size: 0x28
 */
extern "C" void fn_80068B70(void*)
{
	SetPointFlags(1);
}
