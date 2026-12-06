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

/**
 * @note Address: 0x800B2FD8
 * @note Size: 0xC
 */
extern "C" void fn_800B2FD8(CObjVec* value, f32 y)
{
	value->y         = y;
	value->mTarget.y = y;
}

/**
 * @note Address: 0x800B2FE4
 * @note Size: 0x8
 */
extern "C" s32 fn_800B2FE4(const CXObj* object)
{
	return object->mAnimId;
}

/**
 * @note Address: 0x800B2FEC
 * @note Size: 0x1C
 */
extern "C" void fn_800B2FEC(CObjVec* value, f32 x, f32 y, f32 z)
{
	value->x         = x;
	value->y         = y;
	value->z         = z;
	value->mTarget.x = x;
	value->mTarget.y = y;
	value->mTarget.z = z;
}

/**
 * @note Address: 0x800B3008
 * @note Size: 0x8
 */
extern "C" void fn_800B3008(CVec* value, f32 z)
{
	value->z = z;
}

/**
 * @note Address: 0x800B3010
 * @note Size: 0x8
 */
extern "C" void fn_800B3010(CVec* value, f32 x)
{
	value->x = x;
}

/**
 * @note Address: 0x800B3018
 * @note Size: 0x34
 */
extern "C" f32 fn_800B3018(f32 angle)
{
	angle = WrapAngle(angle);
	return angle;
}

/**
 * @note Address: 0x800B304C
 * @note Size: 0x8
 */
extern "C" u32 fn_800B304C(const XAction* action)
{
	return action->mMoveDirection;
}

/**
 * @note Address: 0x800B3054
 * @note Size: 0x8
 */
extern "C" f32 fn_800B3054(const XActHang* act)
{
	return act->mFloorDistance;
}

/**
 * @note Address: 0x800B305C
 * @note Size: 0x8
 */
extern "C" Vec* fn_800B305C(XActHang* act)
{
	return &act->mFloorAnchor;
}

/**
 * @note Address: 0x800B3064
 * @note Size: 0x24
 */
extern "C" bool fn_800B3064(const XAction* action, s32 wanted)
{
	return (u8)(action->mTarget->mFloors[action->mTargetFloor].mId == wanted);
}

/**
 * @note Address: 0x800B3088
 * @note Size: 0x8
 */
extern "C" void fn_800B3088(CObjVec* value, f32 z)
{
	value->mSpeed.z = z;
}

/**
 * @note Address: 0x800B3090
 * @note Size: 0x8
 */
extern "C" void fn_800B3090(CObjVec* value, f32 x)
{
	value->mSpeed.x = x;
}

/**
 * @note Address: 0x800B3098
 * @note Size: 0x8
 */
extern "C" CVec* fn_800B3098(CObjVec* value)
{
	return &value->mSpeed;
}

/**
 * @note Address: 0x800B30A0
 * @note Size: 0x20
 */
extern "C" f32 fn_800B30A0(const Vec* value)
{
	return PSVECMag((Vec*)value);
}

/**
 * @note Address: 0x800B30C0
 * @note Size: 0x8
 */
extern "C" CVec* fn_800B30C0(CObjVec* value)
{
	return &value->mTarget;
}

/**
 * @note Address: 0x800B30C8
 * @note Size: 0x8
 */
extern "C" void fn_800B30C8(CObjVec* value, f32 z)
{
	value->mTarget.z = z;
}

/**
 * @note Address: 0x800B30D0
 * @note Size: 0x8
 */
extern "C" void fn_800B30D0(CObjVec* value, f32 x)
{
	value->mTarget.x = x;
}

/**
 * @note Address: 0x800B30D8
 * @note Size: 0x24
 */
extern "C" f32 fn_800B30D8(f32 angle)
{
	return cos(angle);
}

/**
 * @note Address: 0x800B30FC
 * @note Size: 0x8
 */
extern "C" f32 fn_800B30FC(const XObjChr* chr)
{
	return chr->_A40;
}

/**
 * @note Address: 0x800B3104
 * @note Size: 0x24
 */
extern "C" f32 fn_800B3104(f32 angle)
{
	return sin(angle);
}

/**
 * @note Address: 0x800B3128
 * @note Size: 0x8
 */
extern "C" XObj* fn_800B3128(const XAction* action)
{
	return action->mTarget;
}

/**
 * @note Address: 0x800B3130
 * @note Size: 0x14
 */
extern "C" bool fn_800B3130(const XActHang* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

/**
 * @note Address: 0x800B3144
 * @note Size: 0x8
 */
extern "C" CVec* fn_800B3144(XObj* object)
{
	return &object->_264;
}

/**
 * @note Address: 0x800B314C
 * @note Size: 0x8
 */
extern "C" CObjVec* fn_800B314C(CXObj* object)
{
	return &object->mMoveTranslate;
}

/**
 * @note Address: 0x800B3154
 * @note Size: 0x14
 */
extern "C" XObj* fn_800B3154(const CGame* game, s32 index)
{
	return game->mObjects[index];
}

/**
 * @note Address: 0x800B3168
 * @note Size: 0x14
 */
extern "C" bool fn_800B3168(const XAction* action)
{
	return action->mTarget != NULL;
}

/**
 * @note Address: 0x800B317C
 * @note Size: 0x14
 */
extern "C" bool fn_800B317C(const XActPush* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

/**
 * @note Address: 0x800B3190
 * @note Size: 0x1C
 */
extern "C" CVec fn_800B3190(f32 x, f32 y, f32 z)
{
	return CVec(x, y, z);
}

/**
 * @note Address: 0x800B31AC
 * @note Size: 0xC
 */
extern "C" u32 fn_800B31AC(const XObjChr* chr, u32 mask)
{
	return mask & chr->_980.mFlags;
}
