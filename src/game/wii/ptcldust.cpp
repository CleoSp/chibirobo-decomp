// The dust particles and CPtclOne's init. The destructors of CPtclDust3 and CPtclDust2 (0x8004328C,
// 0x800432CC) come out with their vtables.
#include "game/wii/cgs.h"
#include "game/wii/cprimitive.h"
#include <cmath>
#include "game/wii/cptcl.h"

/**
 * @note Address: 0x80042C54
 * @note Size: 0x16C
 */
void CPtclDust2::Update(u32 frames)
{
	if (!mActive) {
		return;
	}
	if (mAlphaStep < 0.0f) {
		if ((mAlpha -= mAlphaStep * (f32)frames) >= 1.0f) {
			mAlphaStep = -mAlphaStep;
		}
	}
	if (mAlphaStep > 0.0f) {
		if ((mAlpha -= mAlphaStep * (f32)frames) <= 0.0f) {
			mActive = false;
			mAlpha  = 0.0f;
			return;
		}
	}
	mVel.y -= 0.05f * (f32)frames;
	mPos += mVel * (f32)frames;
	mAngle += mAngleSpeed;
}

/**
 * @note Address: 0x80042DC0
 * @note Size: 0x1C4
 */
void CPtclDust2::Draw(CGs* gs)
{
	if (!mActive) {
		return;
	}
	u32 color  = (mColor & 0xFFFFFF00) | (u8)(s32)((f32)(mColor & 0xFF) * mAlpha);
	f32 radius = 1.5f * fmaxf(mSize.x, mSize.y);
	if (mTex != NULL) {
		gs->mCurTevStage->SetMode(GX_MODULATE);
		Vec rot = { 0.0f, 0.0f, 0.0f };
		rot.z   = mAngle;
		DrawGsTexturedQuad(gs, mTex, color, color, color, color, mPos.x, mPos.y, mPos.z, radius, radius, rot.x, rot.y, rot.z);
		gs->mCurTevStage->SetMode(GX_PASSCLR);
	} else {
		// two triangles make a star
		Vec first = { 0.0f, 0.0f, 0.0f };
		first.z   = mAngle;
		DrawGsCircle(gs, 3, color, color, mPos.x, mPos.y, mPos.z, radius, radius, first.x, first.y, first.z);
		Vec second = { 0.0f, 0.0f, 0.0f };
		second.z   = THIRD_PI + mAngle;
		DrawGsCircle(gs, 3, color, color, mPos.x, mPos.y, mPos.z, radius, radius, second.x, second.y, second.z);
	}
}

/**
 * @note Address: 0x80042F84
 * @note Size: 0x158
 */
void CPtclDust3::Update(u32 frames)
{
	if (!mActive) {
		return;
	}
	if (mAlphaStep < 0.0f) {
		if ((mAlpha -= mAlphaStep * (f32)frames) >= 1.0f) {
			mAlphaStep = -mAlphaStep;
		}
	}
	if (mAlphaStep > 0.0f) {
		if ((mAlpha -= mAlphaStep * (f32)frames) <= 0.0f) {
			mActive = false;
			mAlpha  = 0.0f;
			return;
		}
	}
	mPos += mVel * (f32)frames;
	mAngle += mAngleSpeed;
}

/**
 * @note Address: 0x800430DC
 * @note Size: 0x1A0
 */
void CPtclDust3::Draw(CGs* gs)
{
	if (!mActive) {
		return;
	}
	f32 width     = 2.0f * (mSize.x * std::sinf(0.8f * (PI * mAlpha)));
	f32 height    = 2.0f * (mSize.y * std::sinf(0.8f * (PI * mAlpha)));
	u32 edgeColor = mColor & 0xFFFFFF00;
	u32 color     = (mColor & 0xFFFFFF00) | ((u32)(s32)((f32)(mColor & 0xFF) * mAlpha) & 0xFF);
	if (mTex != NULL) {
		gs->mCurTevStage->SetMode(GX_MODULATE);
		Vec rot = { 0.0f, 0.0f, 0.0f };
		rot.z   = mAngle;
		DrawGsTexturedQuad(gs, mTex, color, color, color, color, mPos.x, mPos.y, mPos.z, width, height, rot.x, rot.y, rot.z);
		gs->mCurTevStage->SetMode(GX_PASSCLR);
	} else {
		Vec rot = { 0.0f, 0.0f, 0.0f };
		rot.z   = mAngle;
		DrawGsCircle(gs, 8, color, edgeColor, mPos.x, mPos.y, mPos.z, width, height, rot.x, rot.y, rot.z);
	}
}

/**
 * @note Address: 0x8004327C
 * @note Size: 0x10
 */
void CPtclOne::Init()
{
	mActive = false;
	mTex    = NULL;
}
