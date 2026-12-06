#include "game/xobjactor.h"

/**
 * @note Address: 0x80129410
 * @note Size: 0xA4
 */
extern "C" HSD_JObj* fn_80129410(XObjActorPapa* object)
{
	s32 path[3] = { 0, 2, 0 };
	return GetJointByPath(object->mJObj, path, 3);
}

/**
 * @note Address: 0x801294B4
 * @note Size: 0x54
 */
extern "C" CVec fn_801294B4(XObjActorPapa* object)
{
	s32 path[3] = { 0, 2, 0 };
	return fn_8007E7C8(object, 3, path);
}
