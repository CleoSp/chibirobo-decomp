#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/gmath.h"
#include "game/stagedata.h"

extern "C" u32 lbl_8065B2B8;

namespace {
enum SpawnVariant {
	SCRIPT_CONTROLLED    = 0,
	CEILING_DESCENT      = 1,
	WALL_MOUNTED         = 2,
	WALL_MOUNTED_ROTATED = 3,
};

const s32 SCRIPT_STATE        = 0;
const s32 ACTIVE_STATE        = 4;
const s32 DESCENT_STATE       = 6;
const s32 IDLE_STATE          = 8;
const s32 WALL_MOVEMENT_PLANE = 3;

const u32 START_ABOVE_HOME  = 0x40;
const u32 VERTICAL_ONLY     = 0x100;
const u32 HAS_MOVEMENT_AREA = 0x400;
const u32 INVULNERABLE      = 0x8000;
const u32 SUSPEND_MOVEMENT  = 0x08000000;

inline void SetMovementArea(XObjSpider* spider, f32 x, f32 y, f32 z, f32 width, f32 depth)
{
	spider->mAreaPos.x = x;
	spider->mAreaPos.y = y;
	spider->mAreaPos.z = z;
	spider->mAreaWidth = width;
	spider->mAreaDepth = depth;
}
} // namespace

/**
 * @note Address: 0x800F38F4
 * @note Size: 0xA5C
 */
extern "C" void fn_800F38F4(XObj* object)
{
	XObjSpider* spider           = static_cast<XObjSpider*>(object);
	const UnkStageObj& placement = *spider->mCoord._00;
	const Vec pos                = {
        placement.mPos[0] / 100.0f,
        placement.mPos[1] / 100.0f,
        placement.mPos[2] / 100.0f,
	};
	spider->mMoveTranslate.Set(pos);
	spider->mHome    = pos;
	spider->mHeading = DEG2RAD * placement._10[1];
	spider->mRadius  = 20.0f * (placement.mScale[0] / 100.0f);

	switch (spider->_25C) {
	case SCRIPT_CONTROLLED:
		spider->SetState(SCRIPT_STATE);
		spider->mFlags.mFlags |= SUSPEND_MOVEMENT;
		spider->ClaimFreeModelSlot();
		break;

	case CEILING_DESCENT: {
		spider->SetState(DESCENT_STATE);
		spider->mFlags.mFlags |= START_ABOVE_HOME | HAS_MOVEMENT_AREA | INVULNERABLE;
		const s32 stage = lbl_8025C400.mStage;
		if (stage == FindStageIndexByName("stage02")) {
			const f32 width        = 221.0f;
			const f32 depth        = 216.0f;
			const f32 reducedWidth = width * 0.9f;
			const f32 reducedDepth = depth * 0.9f;
			const f32 centerX      = -188.0f + 0.5f * width;
			const f32 centerZ      = 63.0f + 0.5f * depth;
			SetMovementArea(spider, centerX - 0.5f * reducedWidth, 1.0f, centerZ - 0.5f * reducedDepth, reducedWidth, reducedDepth);
		} else {
			SetMovementArea(spider, -127.0f, 0.0f, -127.0f, 254.0f, 254.0f);
		}
		break;
	}

	case WALL_MOUNTED:
	case WALL_MOUNTED_ROTATED:
		spider->SetState(IDLE_STATE);
		spider->mFlags.mFlags |= INVULNERABLE;
		SetMovementArea(spider, -52.0f, 0.0f, 0.0f, 104.0f, 0.0f);
		spider->mCarryMode    = WALL_MOVEMENT_PLANE;
		spider->mWallAnchor.z = spider->mMoveTranslate.z;
		spider->ClaimFreeModelSlot();

		if (spider->_25C == WALL_MOUNTED_ROTATED) {
			// Retail sets this flag only for the variant using the placement's Z rotation.
			spider->mFlags.mFlags |= 0x02000000;
			spider->mHeading = DEG2RAD * placement._10[2];
		}
		break;

	default:
		spider->SetState(ACTIVE_STATE);
		spider->mFlags.mFlags |= HAS_MOVEMENT_AREA;
		SetMovementArea(spider, -50.0f, 0.0f, -58.0f, 80.0f, 134.0f);
		break;
	}

	if (spider->mFlags.Check(START_ABOVE_HOME)) {
		spider->mFlags.mFlags |= XObjSpider::DRAW_DESCENT_LINE | VERTICAL_ONLY;
		spider->mMoveTranslate.y = spider->mHome.y + (f32)spider->mPlacementParam1;
	}
}

/**
 * @note Address: 0x800F4350
 * @note Size: 0x4C8
 */
extern "C" void fn_800F4350(XObj* object)
{
	XObjSpider* spider     = static_cast<XObjSpider*>(object);
	const Vec zero         = { 0.0f, 0.0f, 0.0f };
	spider->mHeading       = 0.0f;
	spider->mSpeed         = 0.0f;
	spider->mTargetHeading = 0.0f;
	spider->_98C           = 0.0f;
	spider->mTurnSpeed     = 0.1f;
	spider->mHeightStep    = 0.0f;
	spider->mState         = 0;
	spider->mPrevState     = 0;
	spider->mPhase         = 0;
	spider->mCounter       = 0;
	spider->mFlags.mFlags  = 0;
	spider->mDefeatTicks   = 0;
	spider->_9C0           = 1.0f;
	spider->_9C4           = 1.0f;

	spider->mHitPos         = zero;
	spider->mHome           = zero;
	spider->mWallAnchor     = zero;
	spider->mTravelTarget   = zero;
	spider->mAttackOrigin   = zero;
	spider->mContactPoint   = zero;
	spider->mAttackReach    = 0.0f;
	spider->mAttackProgress = 0.0f;
	spider->mAttackActive   = 0;
	spider->_A48            = 0;
	spider->mHitStrength    = 0.0f;
	spider->mCarryMode      = 0;
	spider->mInitialHits    = 3;
	spider->mHits           = spider->mInitialHits;

	spider->mCommand            = 0;
	spider->mArgs[0]            = 0;
	spider->_A88                = 0;
	spider->mDescentLineOpacity = 1.0f;
	spider->mStatus.mFlags |= 8ULL;

	spider->mCarry.mPos.Set(zero);
	spider->mCarry._10.Set(zero);
	spider->mCarry.mAngle        = 0.0f;
	spider->mCarry._24           = 0.0f;
	spider->mCarry.mPhase        = CarryInfo::IDLE;
	spider->mCarry._2C           = 0;
	spider->mCarry.mFlags.mFlags = 0;
	spider->mCarry.mObject       = NULL;
	spider->mRadius              = 20.0f;
	spider->mSlotCarry.mObject   = NULL;
	spider->mSlot                = 255;

	spider->mAreaPos   = zero;
	spider->mAreaWidth = 0.0f;
	spider->mAreaDepth = 0.0f;
	spider->mStartPos  = zero;
	spider->_A6C       = 0.0f;

	spider->_B10      = 2;
	spider->_B14      = 0;
	spider->_B18      = 0;
	spider->_B1C      = 0;
	spider->_B20      = 0;
	spider->_B24      = 100;
	spider->_B28      = 100;
	spider->_B2C      = 100;
	spider->_B54      = 0;
	spider->_B50      = 0;
	spider->mEffect   = NULL;
	spider->mEffectId = 0;
	spider->mEffectOn = 0;
	for (u32 i = 0; i < ARRAY_SIZE(spider->mModelMounts); ++i) {
		spider->mModelMounts[i].mObject = NULL;
		spider->mModelMounts[i].mJoint  = NULL;
	}
	if (spider->_258 == 0) {
		fn_800EA99C(&lbl_8065B2B8);
	}
	spider->mDamageFlash         = 0;
	spider->mDamageFlashTicks    = 0;
	spider->mBlockingSpiderIndex = -1;
	spider->mRumbleState         = 0;
	spider->mRumbleTicks         = 0;
}
