#include "game/xobjspidersmall.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/stagedata.h"

namespace {
inline void SetMovementArea(XObjSpiderSmall* spider, f32 x, f32 y, f32 z, f32 width, f32 depth)
{
	spider->mAreaPos.x = x;
	spider->mAreaPos.y = y;
	spider->mAreaPos.z = z;
	spider->mAreaWidth = width;
	spider->mAreaDepth = depth;
}

inline bool IsCurrentStage(const char* name)
{
	const s32 stage = lbl_8025C400.mStage;
	return stage == FindStageIndexByName(name);
}
} // namespace

/**
 * @note Address: 0x800FF168
 * @note Size: 0x998
 */
extern "C" void fn_800FF168(XObjSpiderSmall* spider)
{
	spider->vf12C(1, 0, 0, 0, 0.0f);
	const UnkStageObj& placement = *spider->mCoord._00;
	const Vec position           = {
        placement.mPos[0] / 100.0f,
        placement.mPos[1] / 100.0f,
        placement.mPos[2] / 100.0f,
	};
	spider->mMoveTranslate.Set(position);
	spider->mHome    = position;
	spider->mHeading = DEG2RAD * placement._10[1];
	spider->mRadius  = 16.0f * (placement.mScale[0] / 100.0f);

	switch (spider->_25C) {
	case 0:
		spider->SetState(3);
		break;
	case 1:
		spider->SetState(5);
		break;
	case 2:
		spider->SetState(6);
		break;
	case 3:
		spider->SetState(8);
		break;
	default:
		spider->SetState(0);
		spider->mSpiderStatus.mFlags |= 0x8000;
		return;
	}

	spider->mRadius           = 4.0f / 3.0f;
	spider->mInitialHitPoints = 3;
	spider->mHitPoints        = spider->mInitialHitPoints;
	spider->mTargetRadius     = 96.0f;
	spider->mTargetPos        = spider->mHome;

	if (spider->_25C == 0) {
		if (IsCurrentStage("stage07")) {
			SetMovementArea(spider, -102.85f, 0.0f, -335.27f, 150.0f, 134.0f);
		} else if (IsCurrentStage("stage01")) {
			if (spider->mHome.y > 70.0f)
				SetMovementArea(spider, -306.38f, 75.84f, -33.31f, 80.0f, 100.0f);
			else
				SetMovementArea(spider, -150.97f, 0.0f, -100.32f, 150.0f, 134.0f);
		} else if (IsCurrentStage("stage02")) {
			if (spider->mHome.x > 0.0f)
				SetMovementArea(spider, 25.65f, 0.31f, 2.28f, 166.0f, 197.0f);
			else
				SetMovementArea(spider, -184.75f, 0.31f, -219.72f, 138.0f, 171.0f);
		} else {
			SetMovementArea(spider, 2.97f, 0.0f, 47.15f, 180.0f, 180.0f);
		}
	}

	spider->ClaimFreeEffectSlot();
}
