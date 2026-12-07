#include "game/xobjspider.h"
#include "game/cgame.h"
#include "game/globals.h"
#include "game/xchr.h"

extern "C" {
void fn_800F1730(XObjSpider* spider);
void UpdateSpiderShot(XObjSpider* spider, u32 frames);
}

namespace {
const u32 PENDING_HIT  = 0x2;
const u32 HIT_IMMUNITY = 0x10;
const s32 DEFEATED     = 3;
} // namespace

/**
 * @note Address: 0x800F1B10
 * @note Size: 0x840
 */
extern "C" void fn_800F1B10(XObjSpider* spider, u32 frames)
{
	CGame& game = lbl_8025C400;
	switch (spider->mDamageFlash) {
	case 0:
		if (spider->mFlags.Check(PENDING_HIT) && !spider->mFlags.Check(HIT_IMMUNITY)) {
			fn_8001E660((CSound*)&game.mSound, 0x12A);
			spider->mFlags.mFlags &= ~PENDING_HIT;
			const f32 strongHit = (s32)GetPlayerActionParameter(31) / 100.0f;
			spider->mHits -= spider->mHitStrength >= strongHit ? 5 : 1;
			if (spider->mHits <= 0) {
				spider->mHits  = 0;
				spider->mSpeed = 0.0f;
				spider->SetState(DEFEATED);
			} else {
				spider->mDamageFlash      = 1;
				spider->mDamageFlashTicks = 0;
			}
			spider->mFlags.mFlags |= HIT_IMMUNITY;
		}
		break;
	case 1:
		spider->vf12C(1, spider->mCounter % 30 < 15 ? 128 : 0, 0, 0, 0.0f);
		if (++spider->mDamageFlashTicks > 20) {
			spider->mFlags.mFlags &= ~HIT_IMMUNITY;
			spider->vf12C(1, 0, 0, 0, 0.0f);
			spider->mDamageFlashTicks = 0;
			spider->mDamageFlash      = 0;
		}
		break;
	}

	const Vec playerPos = game.mPlayer->mMoveTranslate;
	const Vec& contact  = spider->mContactPoint;
	bool canHitPlayer;
	if (spider->mCarryMode == 3) {
		// Project the attack point onto the player's wall plane.
		const Vec wallPoint = { contact.x, contact.y, playerPos.z };
		const f32 x         = playerPos.x - wallPoint.x;
		const f32 y         = (8.0f + playerPos.y) - wallPoint.y;
		const f32 z         = playerPos.z - wallPoint.z;
		canHitPlayer        = sqrtf(z * z + (x * x + y * y)) < 8.0f && spider->mFlags.Check(XObjSpider::CAN_HIT_PLAYER);
	} else {
		const f32 x  = playerPos.x - contact.x;
		const f32 z  = playerPos.z - contact.z;
		canHitPlayer = sqrtf(z * z + x * x) < 2.0f && spider->mFlags.Check(XObjSpider::CAN_HIT_PLAYER)
		            && Abs(playerPos.y - spider->mMoveTranslate.y) < 4.0f;
	}
	if (canHitPlayer) {
		game.mPlayer->vf138(playerPos, 7.0f);
		if (!spider->mCarry.mFlags.Check(CarryInfo::INTERRUPTED)) {
			XObj* model = lbl_8037E5C0[spider->mSlot];
			if (model != NULL && spider->mCarry.mPhase == CarryInfo::PLAY) {
				HSD_AObj* animation = GetAObj(model->mJObj);
				const f32 end       = animation != NULL ? HSD_AObjGetEndFrame(animation) : 0.0f;
				animation           = GetAObj(model->mJObj);
				const f32 current   = animation != NULL ? HSD_AObjGetCurrentFrame(animation) : 0.0f;
				model->SetAnim(2, TRUE, NULL, NULL, NULL, end - current, 1.0f, 0.0f, 10.0f);
				++spider->mCarry.mPhase;
				spider->mCarry.mFlags.mFlags |= CarryInfo::INTERRUPTED;
			}
		}
	}

	fn_800F1730(spider);
	UpdateSpiderShot(spider, frames);
}
