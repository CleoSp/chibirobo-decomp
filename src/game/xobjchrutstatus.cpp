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

extern "C" {
u32 CheckStageFlag(s32 stage, u32 mask);
}

/**
 * @note Address: 0x800B26B4
 * @note Size: 0x8
 */
extern "C" u32 fn_800B26B4(const CXObj* object)
{
	return object->mId;
}

/**
 * @note Address: 0x800B26BC
 * @note Size: 0x14
 */
extern "C" u64 fn_800B26BC(const XObj* object, u64 mask)
{
	return object->mStatus.mFlags & mask;
}

/**
 * @note Address: 0x800B26D0
 * @note Size: 0x1C
 */
extern "C" XObj* fn_800B26D0(const CGame* game, s32 list, s32 index)
{
	return game->mDrawLists[list].mObjects[index];
}

/**
 * @note Address: 0x800B26EC
 * @note Size: 0x78
 */
extern "C" void fn_800B26EC(CJObj*, HSD_JObj* jobj, Vec* scale)
{
	HSD_JObjGetScale(jobj, scale);
}

/**
 * @note Address: 0x800B2764
 * @note Size: 0x7C
 */
extern "C" HSD_JObj* fn_800B2764(const CJObj* object, s32 depth, s32* path)
{
	return GetJointByPath(object->mJObj, path, depth);
}

/**
 * @note Address: 0x800B27E0
 * @note Size: 0xBC
 */
extern "C" Vec fn_800B27E0(XObjFloor* const* floors, s32 index)
{
	Vec value = lbl_8037827C;
	value.x   = (*floors)[index]._04[0] / 100.0f;
	value.y   = (*floors)[index]._04[1] / 100.0f;
	value.z   = (*floors)[index]._04[2] / 100.0f;
	return value;
}

/**
 * @note Address: 0x800B289C
 * @note Size: 0xBC
 */
extern "C" Vec fn_800B289C(XObjFloor* const* floors, s32 index)
{
	Vec value = lbl_80378288;
	value.x   = (*floors)[index]._14[0] / 100.0f;
	value.y   = (*floors)[index]._14[1] / 100.0f;
	value.z   = (*floors)[index]._14[2] / 100.0f;
	return value;
}

/**
 * @note Address: 0x800B2958
 * @note Size: 0x1C
 */
extern "C" void fn_800B2958(CObjVec* value, const Vec& target)
{
	value->mTarget.Set(target);
}

/**
 * @note Address: 0x800B2974
 * @note Size: 0x10
 */
extern "C" void fn_800B2974(CVec* value, f32 x, f32 y, f32 z)
{
	value->Set(x, y, z);
}

/**
 * @note Address: 0x800B2984
 * @note Size: 0x10
 */
extern "C" void fn_800B2984(CObjVec* value, f32 x, f32 y, f32 z)
{
	value->mSpeed.Set(x, y, z);
}

/**
 * @note Address: 0x800B2994
 * @note Size: 0x24
 */
extern "C" void fn_800B2994(Vec* value, f32 scale)
{
	PSVECScale(value, value, scale);
}

/**
 * @note Address: 0x800B29B8
 * @note Size: 0x8
 */
extern "C" bool fn_800B29B8()
{
	return true;
}

/**
 * @note Address: 0x800B29C0
 * @note Size: 0x8
 */
extern "C" bool fn_800B29C0()
{
	return true;
}

/**
 * @note Address: 0x800B29C8
 * @note Size: 0x2C
 */
extern "C" u8 fn_800B29C8(const XActCopter* act)
{
	return act->mState == 0 || act->mState == 6 || act->mState == 9;
}

/**
 * @note Address: 0x800B29F4
 * @note Size: 0x8
 */
extern "C" bool fn_800B29F4()
{
	return true;
}

/**
 * @note Address: 0x800B29FC
 * @note Size: 0x8
 */
extern "C" bool fn_800B29FC()
{
	return true;
}

/**
 * @note Address: 0x800B2A04
 * @note Size: 0x24
 */
extern "C" u8 fn_800B2A04(const XActRope* act)
{
	return act->mState == 0 || act->mState == 10;
}

/**
 * @note Address: 0x800B2A28
 * @note Size: 0x24
 */
extern "C" u8 fn_800B2A28(const XActLadder* act)
{
	return act->mState == 0 || act->mState == 11;
}

/**
 * @note Address: 0x800B2A4C
 * @note Size: 0x24
 */
extern "C" u8 fn_800B2A4C(const XActJump* act)
{
	return act->mState == 0 || act->mState == 4;
}

/**
 * @note Address: 0x800B2A70
 * @note Size: 0x10
 */
extern "C" bool fn_800B2A70(const XActHang* act)
{
	return (u8)(act->mState == 0);
}

/**
 * @note Address: 0x800B2A80
 * @note Size: 0x8
 */
extern "C" bool fn_800B2A80()
{
	return true;
}

/**
 * @note Address: 0x800B2A88
 * @note Size: 0x34
 */
extern "C" CVec* fn_800B2A88(CVec* value)
{
	PSVECNormalize(value, value);
	return value;
}

struct XObjMapHit {
	s32 mTriangle; // _00
	s32 mTrigon;   // _04
	f32 mHeight;   // _08
};

/**
 * @note Address: 0x800B2ABC
 * @note Size: 0xF4
 */
extern "C" bool fn_800B2ABC(XObjMap* map, Vec* pos, XObjMapHit* hit, Vec* tri)
{
	f32 limit = 0.2f + pos->y;
	s32 start;
	for (start = 0; start < map->mTrigonCount; ++start) {
		if (map->mTrigon[map->mTrigonOrder[start]].mMinY <= limit)
			goto found;
	}
	start = 0;
found:
	s32 count = map->mTrigonCount;
	for (s32 i = 0; i < count; ++i) {
		s32 index    = map->mTrigonOrder[(start + i) % count];
		s32 triangle = map->mTrigon[index].Check(pos, &hit->mHeight, tri);
		if (triangle >= 0) {
			hit->mTrigon   = index;
			hit->mTriangle = triangle;
			return true;
		}
	}
	return false;
}

/**
 * @note Address: 0x800B2BB0
 * @note Size: 0x20
 */
extern "C" void fn_800B2BB0(XObjChr* chr, s32 state, BOOL restart)
{
	chr->mTumble.mState = state;
	if (restart) {
		chr->mTumble.mFade.mActive = TRUE;
		chr->mTumble.mFade.mAmount = 0.0f;
	}
}

extern "C" s32 lbl_8065B260;

/**
 * @note Address: 0x800B2BD0
 * @note Size: 0x12C
 */
extern "C" void fn_800B2BD0(XObjPlug* plug, BOOL resetJoint)
{
	plug->_D3C = 0;
	if (resetJoint) {
		s32 path       = lbl_8065B260;
		HSD_JObj* jobj = GetJointByPath(plug->mJObj, &path, 1);
		HSD_JObjSetRotationX(jobj, 0.0f);
	}
}

/**
 * @note Address: 0x800B2CFC
 * @note Size: 0xC
 */
extern "C" XSound* fn_800B2CFC(CGame* game)
{
	return &game->mSound;
}

/**
 * @note Address: 0x800B2D08
 * @note Size: 0x24
 */
extern "C" u32 fn_800B2D08(const CGame* game, u32 mask)
{
	return CheckStageFlag(game->mStage, mask);
}

/**
 * @note Address: 0x800B2D2C
 * @note Size: 0x14
 */
extern "C" bool fn_800B2D2C(const XActRadar* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

/**
 * @note Address: 0x800B2D40
 * @note Size: 0x14
 */
extern "C" bool fn_800B2D40(const XActPopper* act, s32 wanted)
{
	return (u8)(wanted == act->mState);
}

/**
 * @note Address: 0x800B2D54
 * @note Size: 0x8
 */
extern "C" CVec* fn_800B2D54(XObjPlug* plug)
{
	return &plug->mCord._6C;
}

/**
 * @note Address: 0x800B2D5C
 * @note Size: 0x8
 */
extern "C" bool fn_800B2D5C()
{
	return true;
}

/**
 * @note Address: 0x800B2D64
 * @note Size: 0x8
 */
extern "C" bool fn_800B2D64()
{
	return true;
}

/**
 * @note Address: 0x800B2D6C
 * @note Size: 0x54
 */
extern "C" u8 fn_800B2D6C(const XActCopter* act)
{
	s32 state = act->mState;
	return (state == 0 || state == 3 || state == 4 || state == 7 || state == 8 || state == 5 || state == 6 || state == 9);
}

/**
 * @note Address: 0x800B2DC0
 * @note Size: 0x24
 */
extern "C" u8 fn_800B2DC0(const XActTumble* act)
{
	return (act->mState != 8 && act->mState != 9);
}

/**
 * @note Address: 0x800B2DE4
 * @note Size: 0x34
 */
extern "C" u8 fn_800B2DE4(const XActRope* act)
{
	s32 state = act->mState;
	return (state == 0 || state == 9 || state == 10 || state == 11);
}

/**
 * @note Address: 0x800B2E18
 * @note Size: 0x2C
 */
extern "C" u8 fn_800B2E18(const XActLadder* act)
{
	s32 state = act->mState;
	return (state == 0 || state == 10 || state == 11);
}

/**
 * @note Address: 0x800B2E44
 * @note Size: 0x3C
 */
extern "C" u8 fn_800B2E44(const XActJump* act)
{
	s32 state = act->mState;
	return (state == 0 || state == 2 || state == 3 || state == 4 || state == 17);
}

/**
 * @note Address: 0x800B2E80
 * @note Size: 0x24
 */
extern "C" u8 fn_800B2E80(const XActHang* act)
{
	return (act->mState == 0 || act->mState == 10);
}

/**
 * @note Address: 0x800B2EA4
 * @note Size: 0xC
 */
extern "C" s32 fn_800B2EA4(const CGame* game)
{
	return game->_8580;
}

/**
 * @note Address: 0x800B2EB0
 * @note Size: 0x8
 */
extern "C" u32 fn_800B2EB0(const XObjPlug* plug)
{
	return plug->_D3C;
}

/**
 * @note Address: 0x800B2EB8
 * @note Size: 0x18
 */
extern "C" void* fn_800B2EB8(const CGame* game, s32 index)
{
	s32 stride  = game->mPools[0].mStride;
	u8* entries = game->mPools[0].mObjects;
	return entries + index * stride;
}

/**
 * @note Address: 0x800B2ED0
 * @note Size: 0x8
 */
extern "C" void fn_800B2ED0(CObjVec* value, f32 y)
{
	value->mSpeed.y = y;
}

/**
 * @note Address: 0x800B2ED8
 * @note Size: 0x28
 */
extern "C" void fn_800B2ED8(CObjVec* value, const Vec& v)
{
	f32 x = v.x, y = v.y, z = v.z;
	value->x         = x;
	value->y         = y;
	value->z         = z;
	value->mTarget.x = x;
	value->mTarget.y = y;
	value->mTarget.z = z;
}
