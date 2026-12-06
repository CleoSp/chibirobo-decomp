#include "game/xobjactor.h"
#include "game/stagedata.h"
#include "game/xobjs.h"

struct ActorToyAnimationData {
	s32 jointPathIndices[26];
	AnimSfxEvent sounds110[19];
	f32 movementSpeeds[60];
	Vec positions[7];
	AnimSfxEvent sounds6F[5];
	AnimSfxEvent sounds1FC[8];
	AnimSfxEvent sounds26CAnd485[2];
	AnimSfxEvent sounds159[2];
	AnimSfxEvent sounds117[12];
	AnimSfxEvent sounds1FB[4];
	AnimSfxEvent sounds317[8];
	AnimSfxEvent sounds25E[5];
};
STATIC_ASSERT(sizeof(ActorToyAnimationData) == 0x7C4);
extern "C" ActorToyAnimationData gActorToyAnimationData;

/**
 * @note Address: 0x80122978
 * @note Size: 0x64
 */
void XObjActorToy::Release()
{
	mFirst.Release();
	mSecond.Release();
	fn_800911C0(this);
	mLoad      = 0;
	mShownPart = 0;
}

/**
 * @note Address: 0x801229DC
 * @note Size: 0x1E8
 */
BOOL XObjActorToy::vf9C(const CoordInfo& info)
{
	switch (GetKind()) {
	case 0xF: // Load the toy and its two parts in stages.
		switch (mLoad) {
		case 0:
			if (!fn_80107F18(this, info))
				break;
			++mLoad;
			// fall through
		case 1:
			if (!mFirst.vf9C(CoordInfo(GetSpawnData(42))))
				break;
			mFirst.mStatus.mFlags &= ~0x10000ULL;
			mFirst.SetPos(mMoveTranslate, 0);
			++mLoad;
			// fall through
		case 2:
			if (!mSecond.vf9C(CoordInfo(GetSpawnData(43))))
				break;
			mSecond.mStatus.mFlags &= ~0x10000ULL;
			mSecond.SetPos(mMoveTranslate, 0);
			++mLoad;
			break;
		}
		if (mLoad > 2) {
			mLoad = 0;
			return TRUE;
		}
		return FALSE;
	default:
		return fn_80107F18(this, info) != FALSE;
	}
}

/**
 * @note Address: 0x80122BC4
 * @note Size: 0x174
 */
void XObjActorToy::vf98()
{
	ActorToyAnimationData& definitions = gActorToyAnimationData;
	fn_801081F0(this);
	mLoad      = 0;
	mShownPart = 0;
	mFirst.vf98();
	mSecond.vf98();
	AnimSfxEvent*& table = mAnimSfx.mEvents;
	switch (GetKind()) {
	case 0x6F:
		table = definitions.sounds6F;
		break;
	case 0x110:
		table = definitions.sounds110;
		break;
	case 0x117:
		table = definitions.sounds117;
		break;
	case 0x159:
		table = definitions.sounds159;
		break;
	case 0x1FB:
		table = definitions.sounds1FB;
		break;
	case 0x1FC:
		table = definitions.sounds1FC;
		break;
	case 0x25E:
		table = definitions.sounds25E;
		break;
	case 0x317:
		table = definitions.sounds317;
		break;
	case 0x26C:
	case 0x485:
		table = definitions.sounds26CAnd485;
		break;
	default:
		table = NULL;
		break;
	}
}

/**
 * @note Address: 0x80122D38
 * @note Size: 0x60
 */
void XObjActorToy::vf94()
{
	fn_80108014(this);
	mLoad      = 0;
	mShownPart = 0;
	mFirst.vf94();
	mSecond.vf94();
}

/**
 * @note Address: 0x80122D98
 * @note Size: 0x74
 */
void XObjActorToy::vf90(u32 id)
{
	fn_801083F0(this, id);
	mLoad      = 0;
	mShownPart = 0;
	mFirst.vf90(id);
	mSecond.vf90(id);
}

/**
 * @note Address: 0x80122E0C
 * @note Size: 0x24
 */
void XObjActorJenny::ClearStateHandler()
{
	mState = NULL;
}

/**
 * @note Address: 0x80122E30
 * @note Size: 0x58
 */
void XObjActorJenny::RunStateHandler(u32 frames)
{
	if (mState != NULL)
		(this->*mState)(frames);
}
