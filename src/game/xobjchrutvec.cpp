#include "game/xchr.h"
#include "game/cgame.h"
extern "C" {
#include <dolphin/mtx/vec.h>
}

/**
 * @note Address: 0x800B2F20
 * @note Size: 0xC
 */
extern "C" void SetObjectZAndTarget(CObjVec* value, f32 z)
{
	value->z         = z;
	value->mTarget.z = z;
}

/**
 * @note Address: 0x800B2F2C
 * @note Size: 0xC
 */
extern "C" void SetObjectXAndTarget(CObjVec* value, f32 x)
{
	value->x         = x;
	value->mTarget.x = x;
}

/**
 * @note Address: 0x800B2F38
 * @note Size: 0x14
 */
extern "C" u8 IsLiftActionState(const XActLift* act, s32 wanted)
{
	return wanted == act->mState;
}

/**
 * @note Address: 0x800B2F4C
 * @note Size: 0x28
 */
extern "C" u8 IsPlayerAttachmentEquipped(const XObjChr* chr, s32 wanted)
{
	return wanted == chr->GetAttachment();
}

/**
 * @note Address: 0x800B2F74
 * @note Size: 0x18
 */
extern "C" bool IsEventScriptActive(const CGame* game)
{
	// The first field of the embedded CEvtData is its script read pointer.
	return game->_5D080 != NULL;
}

/**
 * @note Address: 0x800B2F8C
 * @note Size: 0x14
 */
extern "C" u8 IsTumbleActionState(const XActTumble* act, s32 wanted)
{
	return wanted == act->mState;
}

/**
 * @note Address: 0x800B2FA0
 * @note Size: 0x20
 */
extern "C" f32 GetVectorDistance(const Vec* a, const Vec* b)
{
	return PSVECDistance(const_cast<Vec*>(a), const_cast<Vec*>(b));
}

/**
 * @note Address: 0x800B2FC0
 * @note Size: 0x4
 */
extern "C" Vec* GetObjectVectorCurrent(CObjVec* value)
{
	return value;
}
