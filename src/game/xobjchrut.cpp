#include "game/xchr.h"
#include "game/xobjmap.h"
#include "game/cgame.h"
#include "game/coordinfo.h"
#include <math.h>
extern "C" {
#include <dolphin/mtx/vec.h>
#include "game/globals.h"
}

// out of line copies of the small inlines the player code uses, on XObjChr, its actions
// and the objects around it

// todo: cleanup
static inline bool TestStatus(const XObj* object, u64 mask)
{
	return (u8)((object->mStatus.mFlags & mask) != 0);
}

/**
 * @note Address: 0x800B2004
 * @note Size: 0x8
 */
extern "C" s32 fn_800B2004(const XObj* object)
{
	return object->_784;
}

/**
 * @note Address: 0x800B200C
 * @note Size: 0x8
 */
extern "C" bool fn_800B200C()
{
	return false;
}

/**
 * @note Address: 0x800B2014
 * @note Size: 0x34
 */
extern "C" bool fn_800B2014(const XObj* object)
{
	return TestStatus(object, 0x0000008000000000ULL);
}

/**
 * @note Address: 0x800B2048
 * @note Size: 0x34
 */
extern "C" bool fn_800B2048(const XObj* object)
{
	return TestStatus(object, 0x0000000100000000ULL);
}

/**
 * @note Address: 0x800B207C
 * @note Size: 0xC
 */
extern "C" void fn_800B207C(XObjChrLook* look)
{
	look->mActive = FALSE;
}

/**
 * @note Address: 0x800B2088
 * @note Size: 0x18
 */
extern "C" bool fn_800B2088(const CObjVec* value)
{
	return value->mSpeed.y > 0.0f;
}

/**
 * @note Address: 0x800B20A0
 * @note Size: 0x14
 */
extern "C" s32 fn_800B20A0(const CGame* game, s32 index)
{
	return game->GetPools()[index].mUsed;
}

/**
 * @note Address: 0x800B20B4
 * @note Size: 0x10
 */
extern "C" UnkStageObj* fn_800B20B4(const CoordInfo* info, s32 index)
{
	return info->_00 + index;
}

/**
 * @note Address: 0x800B20C4
 * @note Size: 0x8
 */
extern "C" CoordInfo* fn_800B20C4(XObj* object)
{
	return &object->mCoord;
}

/**
 * @note Address: 0x800B20CC
 * @note Size: 0x3C
 */
extern "C" f32 fn_800B20CC(const Vec* from, const Vec* to)
{
	return atan2(to->x - from->x, to->z - from->z);
}

/**
 * @note Address: 0x800B2108
 * @note Size: 0x20
 */
extern "C" void* fn_800B2108(const CGame* game, s32 pool, s32 index)
{
	const XObjPool* entry = &game->GetPools()[pool];
	return entry->mObjects + index * entry->mStride;
}

/**
 * @note Address: 0x800B2128
 * @note Size: 0xC
 */
extern "C" s32 fn_800B2128(const CGame* game)
{
	return game->mObjectCount;
}

/**
 * @note Address: 0x800B2134
 * @note Size: 0x8
 */
extern "C" f32 fn_800B2134(const XObj* object)
{
	return object->_780;
}

/**
 * @note Address: 0x800B213C
 * @note Size: 0x8
 */
extern "C" void fn_800B213C(XAction* action, s32 state)
{
	action->mState = state;
}

/**
 * @note Address: 0x800B2144
 * @note Size: 0x20
 */
extern "C" void fn_800B2144(XObjChr* chr, s32 state, XObj* target)
{
	chr->mRope.SetState(state, target);
}

/**
 * @note Address: 0x800B2164
 * @note Size: 0x34
 */
extern "C" bool fn_800B2164(const XObj* object)
{
	return TestStatus(object, 0x0000001000000000ULL);
}

/**
 * @note Address: 0x800B2198
 * @note Size: 0x20
 */
extern "C" void fn_800B2198(XObjChr* chr, s32 state, XObj* target)
{
	chr->mLadder.SetState(state, target);
}

/**
 * @note Address: 0x800B21B8
 * @note Size: 0x34
 */
extern "C" bool fn_800B21B8(const XObj* object)
{
	return TestStatus(object, 0x0000000800000000ULL);
}

/**
 * @note Address: 0x800B21EC
 * @note Size: 0x44
 */
extern "C" void fn_800B21EC(XObjChr* chr)
{
	XObj* target = chr->mLift.mTarget;
	if (target != NULL) {
		target->mStatus.mFlags &= ~0x0400000000000000ULL;
		chr->mLift.mTarget = NULL;
	}
	chr->mLift.mState = 0;
}

/**
 * @note Address: 0x800B2230
 * @note Size: 0x20
 */
extern "C" void fn_800B2230(XObjChr* chr, s32 state, XObj* target)
{
	chr->mHang.SetState(state, target);
}

/**
 * @note Address: 0x800B2250
 * @note Size: 0x34
 */
extern "C" bool fn_800B2250(const XObj* object)
{
	return TestStatus(object, 0x0000000200000000ULL);
}

/**
 * @note Address: 0x800B2284
 * @note Size: 0x10
 */
extern "C" s32 fn_800B2284(const XObj* object, s32 index)
{
	const s32* entries = &object->_25C;
	return entries[index];
}

/**
 * @note Address: 0x800B2294
 * @note Size: 0x34
 */
extern "C" bool fn_800B2294(const XObj* object)
{
	return TestStatus(object, 0x0000002000000000ULL);
}

/**
 * @note Address: 0x800B22C8
 * @note Size: 0x8
 */
extern "C" void fn_800B22C8(XAction* action, s32 state)
{
	action->mState = state;
}

/**
 * @note Address: 0x800B22D0
 * @note Size: 0x28
 */
extern "C" u8 fn_800B22D0(const XObjChrMenu* menu)
{
	return menu->IsOpen();
}

/**
 * @note Address: 0x800B22F8
 * @note Size: 0x48
 */
extern "C" f32 fn_800B22F8()
{
	return (s32)GetCopterParameter(2) / 100.0f;
}

/**
 * @note Address: 0x800B2340
 * @note Size: 0x48
 */
extern "C" f32 fn_800B2340()
{
	return (s32)GetCopterParameter(1) / 100.0f;
}

/**
 * @note Address: 0x800B2388
 * @note Size: 0x8
 */
extern "C" void fn_800B2388(CObjVec* value, f32 y)
{
	value->mTarget.y = y;
}

/**
 * @note Address: 0x800B2390
 * @note Size: 0x8
 */
extern "C" bool fn_800B2390()
{
	return true;
}

/**
 * @note Address: 0x800B2398
 * @note Size: 0xE4
 */
extern "C" f32 fn_800B2398(f32 value)
{
	return sqrtf(value);
}

/**
 * @note Address: 0x800B247C
 * @note Size: 0x40
 */
extern "C" f32 fn_800B247C(XObjFloor* const* floors, s32 index)
{
	return DEG2RAD * (*floors)[index]._10;
}

/**
 * @note Address: 0x800B24BC
 * @note Size: 0x8
 */
extern "C" s32 fn_800B24BC(const XAction* action)
{
	return action->mTargetFloor;
}

/**
 * @note Address: 0x800B24C4
 * @note Size: 0x8
 */
extern "C" XObjFloor** fn_800B24C4(XObj* object)
{
	return &object->mFloors;
}

/**
 * @note Address: 0x800B24CC
 * @note Size: 0x8
 */
extern "C" CObjVec* fn_800B24CC(CXObj* object)
{
	return &object->mMoveScale;
}

/**
 * @note Address: 0x800B24D4
 * @note Size: 0x8
 */
extern "C" CObjVec* fn_800B24D4(CXObj* object)
{
	return &object->mMoveRotate;
}

/**
 * @note Address: 0x800B24DC
 * @note Size: 0x28
 */
extern "C" s32 fn_800B24DC(const XObj* object)
{
	return object->GetPool();
}

/**
 * @note Address: 0x800B2504
 * @note Size: 0x14
 */
extern "C" s32 fn_800B2504(const CGame* game, s32 list)
{
	return game->mDrawLists[list].mCount;
}

/**
 * @note Address: 0x800B2518
 * @note Size: 0x24
 */
extern "C" void fn_800B2518(XObj* object, u64 mask)
{
	object->mStatus.mFlags &= ~mask;
}

/**
 * @note Address: 0x800B253C
 * @note Size: 0xC
 */
extern "C" u32 fn_800B253C(const XObjChr* chr, u32 mask)
{
	return chr->_980.mFlags & mask;
}

/**
 * @note Address: 0x800B2548
 * @note Size: 0x1C
 */
extern "C" s32 fn_800B2548(const CGame* game, s32 list, s32 index)
{
	return game->mDrawLists[list].mIndices[index];
}

/**
 * @note Address: 0x800B2564
 * @note Size: 0x1C
 */
extern "C" void fn_800B2564(XObj* object, u64 mask)
{
	object->mStatus.mFlags |= mask;
}

/**
 * @note Address: 0x800B2580
 * @note Size: 0x14
 */
extern "C" f32 fn_800B2580(const XObj* object)
{
	return object->_6FC[object->_274];
}

/**
 * @note Address: 0x800B2594
 * @note Size: 0x8
 */
extern "C" f32 fn_800B2594(const XObj* object)
{
	return object->_6F8;
}

/**
 * @note Address: 0x800B259C
 * @note Size: 0x104
 */
extern "C" f32 fn_800B259C(const Vec* a, const Vec* b)
{
	f32 z = a->z - b->z;
	f32 x = a->x - b->x;
	return sqrtf(x * x + z * z);
}
