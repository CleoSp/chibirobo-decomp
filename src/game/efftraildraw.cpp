#include "game/hsd_jobj.h"
#include "game/cgame.h"
#include "game/cgs.h"
#include "game/efftrail.h"
#include "game/ut.h"

/**
 * @note Address: 0x80093C14
 * @note Size: 0x490
 */
extern "C" void DrawSpiralTrail(EffTrail* trail, const CVec& origin)
{
	if (!trail->mActive) {
		return;
	}

	CGs* gs               = (CGs*)lbl_8025C400.mGs;
	gs->mBillboardEnabled = TRUE;
	fn_8019B464(gs->mCurRenderMode, TRUE, 3, FALSE);
	if (gs->mCurRenderMode != NULL) {
		fn_8019B278(gs->mCurRenderMode, FALSE);
	}
	if (gs->mCurTevStage != NULL) {
		fn_8019AED0(gs->mCurTevStage, FALSE);
	}
	if (gs->mCurChannel != NULL) {
		fn_8019AE94(gs->mCurChannel, FALSE);
	}

	Vec top  = origin;
	f32 peak = 0.0f;
	for (s32 i = 0; i < 2; ++i) {
		for (s32 j = 0; j < 10; ++j) {
			const EffTrailPoint& point = trail->mPoint[i][j];
			if (point.mAmount > peak) {
				peak = point.mAmount;
			}
			if (point.mY > top.y) {
				top.y = point.mY;
			}
		}
	}

	f32 size = 15.0f * peak; // the halo at the trail's top

	fn_8019B56C(gs->mCurRenderMode, 1, 4, 5, 15);
	Vec outerRotation = { 0.0f, 0.0f, 0.0f };
	fn_80198258(gs, 32, 0xFFFFFF00 | (u32)(64.0f * peak), 0xFFFFFF00, top.x, top.y, top.z, size, size, outerRotation.x, outerRotation.y,
	            outerRotation.z);
	fn_8019B56C(gs->mCurRenderMode, 1, 2, 4, 15);
	Vec innerRotation = { 0.0f, 0.0f, 0.0f };
	fn_80198258(gs, 32, 0xFFFFFF00 | (u32)(255.0f * peak), 0xFFFFFF00, top.x, top.y, top.z, size, size, innerRotation.x, innerRotation.y,
	            innerRotation.z);

	for (s32 i = 0; i < 2; ++i) {
		for (s32 j = 0; j < 10; ++j) {
			const EffTrailPoint& point = trail->mPoint[i][j];
			// each point: a wide glow disc under a solid core
			const Vec offset = { point.mX, point.mY, point.mZ };
			Vec pos          = origin + offset;
			f32 radius       = 4.0f * point.mAmount;
			f32 angle        = 4.0f * point.mPhase;
			const u32 edge   = point.mColor;
			u32 center       = edge | (u8)(s32)(255.0f * point.mAmount);
			fn_8019B56C(gs->mCurRenderMode, 1, 2, 4, 15);
			Vec glowRotation = { 0.0f, 0.0f, 0.0f };
			glowRotation.z   = angle;
			fn_80198258(gs, 6, 0xFFFFFF20, 0xFFFFFF00, pos.x, pos.y, pos.z, 2.5f * radius, 2.5f * radius, glowRotation.x, glowRotation.y,
			            glowRotation.z);
			fn_8019B56C(gs->mCurRenderMode, 1, 4, 5, 15);
			Vec coreRotation = { 0.0f, 0.0f, 0.0f };
			coreRotation.z   = angle;
			fn_80198258(gs, 3, center, edge, pos.x, pos.y, pos.z, radius, radius, coreRotation.x, coreRotation.y, coreRotation.z);
		}
	}
	gs->mBillboardEnabled = FALSE;
}
