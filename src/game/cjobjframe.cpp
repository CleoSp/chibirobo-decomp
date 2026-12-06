#include "game/xact.h"
#include "game/hsd_jobj.h"
#include "game/ut.h"
#include "game/hsd_cobj.h"

/**
 * @note Address: 0x800A2C70
 * @note Size: 0x14
 */
extern "C" BOOL IsJumpActionState(const XAction* action, s32 state)
{
	return state == action->mState;
}

/**
 * @note Address: 0x800A2C84
 * @note Size: 0x14
 */
extern "C" BOOL IsLadderActionState(const XAction* action, s32 state)
{
	return state == action->mState;
}

/**
 * @note Address: 0x800A2C98
 * @note Size: 0x1C
 */
extern "C" void CopyVecToCVec(CVec& dst, const Vec& src)
{
	dst.x = src.x;
	dst.y = src.y;
	dst.z = src.z;
}

/**
 * @note Address: 0x800A2CB4
 * @note Size: 0x14
 */
extern "C" BOOL IsRopeActionState(const XAction* action, s32 state)
{
	return state == action->mState;
}

// todo: weak copy
/**
 * @note Address: 0x800A2CC8
 * @note Size: 0x1C
 */
extern "C" void fn_800A2CC8(Vec* dst, const Vec* src)
{
	dst->x = src->x;
	dst->y = src->y;
	dst->z = src->z;
}

// todo: weak copy
/**
 * @note Address: 0x800A2CE4
 * @note Size: 0xA4
 */
extern "C" f32 fn_800A2CE4(CJObj* object)
{
	HSD_AObj* aobj = GetAObj(object->mJObj);
	return aobj != NULL ? HSD_AObjGetEndFrame(aobj) : 0.0f;
}

// todo: weak copy
/**
 * @note Address: 0x800A2D88
 * @note Size: 0xA4
 */
extern "C" f32 fn_800A2D88(CJObj* object)
{
	HSD_AObj* aobj = GetAObj(object->mJObj);
	return aobj != NULL ? HSD_AObjGetCurrentFrame(aobj) : 0.0f;
}
