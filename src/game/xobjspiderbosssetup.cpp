#include "game/xobjspiderboss.h"
#include "game/gmath.h"

/**
 * @note Address: 0x80106088
 * @note Size: 0x584
 */
extern "C" void fn_80106088(XObjSpiderBoss* spider)
{
	spider->vf12C(1, 0, 0, 0, 0.0f);
	const UnkStageObj& placement = *spider->mCoord._00;
	const Vec position           = {
        placement.mPos[0] / 100.0f,
        placement.mPos[1] / 100.0f,
        placement.mPos[2] / 100.0f,
	};
	spider->mMoveTranslate.Set(position);
	spider->mBasePos = position;
	spider->mHeading = DEG2RAD * placement._10[1];
	spider->mRadius  = 28.0f * (placement.mScale[0] / 100.0f);
	spider->SetState(0);
	spider->mSpiderStatus.mFlags |= XObjSpiderBoss::INVULNERABLE | XObjSpiderBoss::FROZEN;
}
