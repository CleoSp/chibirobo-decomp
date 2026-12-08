// Screen shakes, fades and the wipe family's shared code, ported to the Wii. The Wii added
// mScaleToWidescreen plus the SetDimensions/Start/StartTransition virtuals, the safe area's
// screen edges and a real refresh rate where the GameCube used FRAME_RATE.
// the Wii MSL's math_api.h ahead of nw4r's math_types.h, as gamedraw.cpp has them
#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h"
#include "nw4r/math/math_types.h"
#include "game/wii/cscrn.h"
#include "game/wii/screenwipegeometry.h"
#include "game/wii/cgame.h"
#include "game/wii/cgs.h"
#include "game/wii/cprimitive.h"
#include "game/gmath.h"
#include "nw4r/math/math_arithmetic.h"
#include <math.h>
#include <cmath>
#include "game/wii/cpadact.h"
#include "game/wii/title.h"
#include "game/wii/globals.h"
#include "game/wii/xobjchr.h"

extern "C" void DrawRoboeyesItemLabels(CScrnRoboeyes* eyes);

// the screen layout globals wii/init.cpp fills in from the console's settings
extern s32 gRefreshRate;
extern s32 gScreenLeft;
extern s32 gScreenRight;
extern s32 gScreenTop;
extern s32 gScreenBottom;
extern f32 gScreenWidthScale; // against the GameCube's 640
extern s32 gPointerScreenWidth;
extern s32 gPointerScreenHeight;

static inline void StepScreenTransition(f32& current, const f32& target, f32& speed, u32 frames)
{
	if (current != target) {
		current += speed * frames;
		if (speed > 0.0f && current >= target) {
			current = target;
			speed   = 0.0f;
		}
		if (speed < 0.0f && current <= target) {
			current = target;
			speed   = 0.0f;
		}
	}
}

static inline void DrawWipeQuad(CGs* gs, const WipeQuad& shape, u32 color)
{
	const Vec* quad = shape.vertices;
	DrawGsVertexQuad(gs, quad[0].x, quad[0].y, quad[0].z, color, quad[1].x, quad[1].y, quad[1].z, color, quad[2].x, quad[2].y, quad[2].z,
	                 color, quad[3].x, quad[3].y, quad[3].z, color);
}

static inline bool SizeStopped(CScrnWipe* wipe)
{
	return 0.0f == wipe->mSpeedWidth && 0.0f == wipe->mSpeedHeight;
}

static inline bool HasColor(CScrnColor* color)
{
	return 0.0f != color->mColor.r || 0.0f != color->mColor.g || 0.0f != color->mColor.b || 0.0f != color->mColor.a;
}

// NONMATCHING: retail copies each corner into the quad word by word, where this build moves x and y as one
// double, and lays the stack out differently; BeginWipe's and FinishWipe's corners are in-order arrays in
// retail as here, but BeginWipeMask and DrawScreenColorOverlay build each corner in a Vec temporary of its
// own, laid out in reverse
static inline void BeginWipe(CGs* gs, s32 mode)
{
	if (mode) {
		Vec corners[4] = {
			{ (f32)gScreenLeft, (f32)gScreenTop, -1.0f },
			{ (f32)gScreenRight, (f32)gScreenTop, -1.0f },
			{ (f32)gScreenRight, (f32)gScreenBottom, -1.0f },
			{ (f32)gScreenLeft, (f32)gScreenBottom, -1.0f },
		};
		WipeQuad quad = { { corners[0], corners[1], corners[2], corners[3] } };
		gs->mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
		DrawWipeQuad(gs, quad, 0);
	}
	gs->mCurRenderState->SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0xFF);
	SetGsChannelEnabled(gs, 0, 0);
	gs->mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gs->mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
}

static inline void FinishWipe(const CScrnWipe* wipe, CGs* gs, s32 mode)
{
	Vec corners[4] = {
		{ (f32)gScreenLeft, (f32)gScreenTop, 0.0f },
		{ (f32)gScreenRight, (f32)gScreenTop, 0.0f },
		{ (f32)gScreenRight, (f32)gScreenBottom, 0.0f },
		{ (f32)gScreenLeft, (f32)gScreenBottom, 0.0f },
	};
	WipeQuad quad = { { corners[0], corners[1], corners[2], corners[3] } };
	u32 color     = ((u32)wipe->mColor.r << 24) | ((u32)wipe->mColor.g << 16) | ((u32)wipe->mColor.b << 8) | (u32)wipe->mColor.a;
	if (mode)
		gs->mCurRenderState->SetZMode(GX_TRUE, GX_LESS, GX_TRUE);
	else
		gs->mCurRenderState->SetZMode(GX_TRUE, GX_LESS, GX_FALSE);
	DrawWipeQuad(gs, quad, color);
	gs->mCurRenderState->SetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 0xFF);
	gs->mCurRenderState->SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
}

static inline void BeginWipeMask(CGs* gs, f32 opacity)
{
	Vec corners[4] = {
		{ (f32)gScreenLeft, (f32)gScreenTop, 0.0f },
		{ (f32)gScreenRight, (f32)gScreenTop, 0.0f },
		{ (f32)gScreenRight, (f32)gScreenBottom, 0.0f },
		{ (f32)gScreenLeft, (f32)gScreenBottom, 0.0f },
	};
	WipeQuad quad = { { corners[0], corners[1], corners[2], corners[3] } };
	gs->mCurRenderState->SetDstAlpha(GX_FALSE, 0);
	gs->mCurRenderState->SetColorUpdate(GX_FALSE);
	gs->mCurRenderState->SetAlphaUpdate(GX_TRUE);
	gs->mCurRenderState->SetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gs->mCurRenderState->SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0xFF);
	gs->mCurRenderState->SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
	gs->mCurTevStage->SetMode(GX_PASSCLR);
	u32 color = 0xFF000000 | (u32)(255.0f - opacity);
	DrawWipeQuad(gs, quad, color);
	gs->mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	u8 ref = (s32)(255.0f - opacity);
	gs->mCurRenderState->SetAlphaCompare(GX_GREATER, ref, GX_AOP_AND, GX_LEQUAL, 0xFF);
}

static inline void EndWipeMask(CGs* gs)
{
	gs->mCurRenderState->SetColorUpdate(GX_TRUE);
	gs->mCurRenderState->SetAlphaUpdate(GX_FALSE);
	gs->mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_INVDSTALPHA, GX_BL_DSTALPHA, GX_LO_SET);
	gs->mCurRenderState->SetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 0xFF);
	gs->mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
}

/**
 * @note Address: 0x8003CEB0
 * @note Size: 0x34
 */
extern "C" void ResetScreenShake(CScrnQuake* quake)
{
	quake->mShake[0].Set(0.0f, 0.0f, 0.0f);
	quake->mShake[1].Set(0.0f, 0.0f, 0.0f);
	quake->mShake[2].Set(0.0f, 0.0f, 0.0f);
	quake->mSign = 1;
}

/**
 * @note Address: 0x8003CEE4
 * @note Size: 0x13C
 */
// NONMATCHING: retail also stores x1, y1, z1 into mShake[1] before taking the absolute values, ours drops those three
// stores; the parameter roundings and the six absolute values are scheduled and coloured differently
extern "C" void StartScreenShake(CScrnQuake* quake, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, f32 time)
{
	quake->mShake[0].Set(x0, y0, z0);
	quake->mShake[1].Set(x1, y1, z1);
	quake->mShake[0].x = nw4r::math::FAbs(quake->mShake[0].x);
	quake->mShake[0].y = nw4r::math::FAbs(quake->mShake[0].y);
	quake->mShake[0].z = nw4r::math::FAbs(quake->mShake[0].z);
	quake->mShake[1].x = nw4r::math::FAbs(quake->mShake[1].x);
	quake->mShake[1].y = nw4r::math::FAbs(quake->mShake[1].y);
	quake->mShake[1].z = nw4r::math::FAbs(quake->mShake[1].z);
	if (time == 0.0f) {
		quake->mShake[2].Set(0.0f, 0.0f, 0.0f);
		quake->mShake[0].Set(quake->mShake[1]);
	} else {
		quake->mShake[2].Set((quake->mShake[1] - quake->mShake[0]) / (gRefreshRate * time));
	}
	quake->mSign = 1;
}

/**
 * @note Address: 0x8003D020
 * @note Size: 0x70
 */
// NONMATCHING: retail copies the stack CVec into the sret slot; the Wii unit's build applies
// NRVO here (same source as the GameCube unit, which matches)
CVec CVec::operator/(f32 divisor) const
{
	CVec result = *this;
	result.x /= divisor;
	result.y /= divisor;
	result.z /= divisor;
	return result;
}

/**
 * @note Address: 0x8003D090
 * @note Size: 0x198
 */
extern "C" void UpdateScreenShake(CScrnQuake* quake, u32 frames)
{
	StepScreenTransition(quake->mShake[0].x, quake->mShake[1].x, quake->mShake[2].x, frames);
	StepScreenTransition(quake->mShake[0].y, quake->mShake[1].y, quake->mShake[2].y, frames);
	StepScreenTransition(quake->mShake[0].z, quake->mShake[1].z, quake->mShake[2].z, frames);
	quake->mSign = -quake->mSign;
}

/**
 * @note Address: 0x8003D228
 * @note Size: 0x1DC
 */
// the speeds are computed alpha first, as retail orders its loads
extern "C" void StartScreenFade(CScrnColor* color, u8 r0, u8 g0, u8 b0, u8 a0, u8 r1, u8 g1, u8 b1, u8 a1, f32 time)
{
	color->mColor.r  = r0;
	color->mColor.g  = g0;
	color->mColor.b  = b0;
	color->mColor.a  = a0;
	color->mTarget.r = r1;
	color->mTarget.g = g1;
	color->mTarget.b = b1;
	color->mTarget.a = a1;
	if (0.0f == time) {
		color->mColor.r = r1;
		color->mColor.g = g1;
		color->mColor.b = b1;
		color->mColor.a = a1;
		color->mSpeed.r = 0.0f;
		color->mSpeed.g = 0.0f;
		color->mSpeed.b = 0.0f;
		color->mSpeed.a = 0.0f;
	} else {
		color->mSpeed.Set(((f32)r1 - (f32)r0) / (gRefreshRate * time), ((f32)g1 - (f32)g0) / (gRefreshRate * time),
		                  ((f32)b1 - (f32)b0) / (gRefreshRate * time), ((f32)a1 - (f32)a0) / (gRefreshRate * time));
	}
}

/**
 * @note Address: 0x8003D404
 * @note Size: 0x178
 */
extern "C" void SetScreenFadeTargetColor(CScrnColor* color, u8 r, u8 g, u8 b, u8 a, f32 time)
{
	color->mTarget.r = r;
	color->mTarget.g = g;
	color->mTarget.b = b;
	color->mTarget.a = a;
	if (0.0f == time) {
		color->mColor.r = r;
		color->mColor.g = g;
		color->mColor.b = b;
		color->mColor.a = a;
		color->mSpeed.r = 0.0f;
		color->mSpeed.g = 0.0f;
		color->mSpeed.b = 0.0f;
		color->mSpeed.a = 0.0f;
	} else {
		color->mSpeed.Set(((f32)r - color->mColor.r) / (gRefreshRate * time), ((f32)g - color->mColor.g) / (gRefreshRate * time),
		                  ((f32)b - color->mColor.b) / (gRefreshRate * time), ((f32)a - color->mColor.a) / (gRefreshRate * time));
	}
}

/**
 * @note Address: 0x8003D57C
 * @note Size: 0x1F8
 */
extern "C" void UpdateScreenFade(CScrnColor* color, u32 frames)
{
	StepScreenTransition(color->mColor.r, color->mTarget.r, color->mSpeed.r, frames);
	StepScreenTransition(color->mColor.g, color->mTarget.g, color->mSpeed.g, frames);
	StepScreenTransition(color->mColor.b, color->mTarget.b, color->mSpeed.b, frames);
	StepScreenTransition(color->mColor.a, color->mTarget.a, color->mSpeed.a, frames);
}

/**
 * @note Address: 0x8003D774
 * @note Size: 0x2B4
 */
extern "C" void DrawScreenColorOverlay(CScrnColor* color, CGs* gs)
{
	if (HasColor(color)) {
		Vec corners[4] = {
			{ (f32)gScreenLeft, (f32)gScreenTop, 0.0f },
			{ (f32)gScreenRight, (f32)gScreenTop, 0.0f },
			{ (f32)gScreenRight, (f32)gScreenBottom, 0.0f },
			{ (f32)gScreenLeft, (f32)gScreenBottom, 0.0f },
		};
		WipeQuad quad = { { corners[0], corners[1], corners[2], corners[3] } };
		u32 packed    = ((u32)color->mColor.r << 24) | ((u32)color->mColor.g << 16) | ((u32)color->mColor.b << 8) | (u32)color->mColor.a;
		SetGsChannelEnabled(gs, 0, 0);
		gs->mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
		gs->mCurRenderState->SetZMode(GX_TRUE, GX_LESS, GX_FALSE);
		DrawWipeQuad(gs, quad, packed);
	}
}

/**
 * @note Address: 0x8003DA28
 * @note Size: 0x70
 */
void CScrnWipe::Reset()
{
	mActive = FALSE;
	mX = mY = 0.0f;
	mWidth = mHeight = 0.0f;
	mTargetWidth = mTargetHeight = 0.0f;
	mSpeedWidth = mSpeedHeight = 0.0f;
	mColor.r                   = 0.0f;
	mColor.g                   = 0.0f;
	mColor.b                   = 0.0f;
	mColor.a                   = 0.0f;
	mTarget.r                  = 0.0f;
	mTarget.g                  = 0.0f;
	mTarget.b                  = 0.0f;
	mTarget.a                  = 0.0f;
	mSpeed.r                   = 0.0f;
	mSpeed.g                   = 0.0f;
	mSpeed.b                   = 0.0f;
	mSpeed.a                   = 0.0f;
	mRotation = mSpeedRotation = 0.0f;
	mScaleToWidescreen         = TRUE;
}

/**
 * @note Address: 0x8003DA98
 * @note Size: 0xF4
 */
void CScrnWipe::SetDimensions(BOOL hideWhenDone, f32 x, f32 y, f32 width, f32 height, f32 targetWidth, f32 targetHeight, f32 time)
{
	mActive       = TRUE;
	mHideWhenDone = hideWhenDone;
	if (mScaleToWidescreen) {
		// the 4:3 picture's left edge on a 16:9 screen
		f32 offset = gGame.mAspectRatio == 1 ? 107.0f : 0.0f;
		if (gGame.mAspectRatio == 1) {
			x += offset;
			width *= gScreenWidthScale;
			height *= gScreenWidthScale;
			targetWidth *= gScreenWidthScale;
			targetHeight *= gScreenWidthScale;
		}
	}
	mX            = x;
	mY            = y;
	mWidth        = width;
	mHeight       = height;
	mTargetWidth  = targetWidth;
	mTargetHeight = targetHeight;
	if (0.0f == time) {
		mWidth      = targetWidth;
		mHeight     = targetHeight;
		mSpeedWidth = mSpeedHeight = 0.0f;
	} else {
		mSpeedWidth  = (targetWidth - width) / (gRefreshRate * time);
		mSpeedHeight = (targetHeight - height) / (gRefreshRate * time);
	}
}

/**
 * @note Address: 0x8003DB8C
 * @note Size: 0x164
 */
void CScrnWipe::Start(u8 r, u8 g, u8 b, u8 a, BOOL hideWhenDone, f32 x, f32 y, f32 width, f32 height, f32 targetWidth, f32 targetHeight,
                      f32 time)
{
	SetDimensions(hideWhenDone, x, y, width, height, targetWidth, targetHeight, time);
	mColor.r  = r;
	mColor.g  = g;
	mColor.b  = b;
	mColor.a  = a;
	mTarget.r = r;
	mTarget.g = g;
	mTarget.b = b;
	mTarget.a = a;
	mSpeed.r  = r;
	mSpeed.g  = g;
	mSpeed.b  = b;
	mSpeed.a  = a;
	if (mHideWhenDone && SizeStopped(this))
		mActive = FALSE;
}

/**
 * @note Address: 0x8003DCF0
 * @note Size: 0x284
 */
void CScrnWipe::StartTransition(u8 r, u8 g, u8 b, u8 a, u8 targetR, u8 targetG, u8 targetB, f32 x, f32 y, f32 width, f32 height,
                                f32 targetWidth, f32 targetHeight, f32 time, u8 targetA, BOOL hideWhenDone)
{
	SetDimensions(hideWhenDone, x, y, width, height, targetWidth, targetHeight, time);
	mColor.r  = r;
	mColor.g  = g;
	mColor.b  = b;
	mColor.a  = a;
	mTarget.r = targetR;
	mTarget.g = targetG;
	mTarget.b = targetB;
	mTarget.a = targetA;
	if (0.0f == time) {
		mColor.r = targetR;
		mColor.g = targetG;
		mColor.b = targetB;
		mColor.a = targetA;
		mSpeed.r = 0.0f;
		mSpeed.g = 0.0f;
		mSpeed.b = 0.0f;
		mSpeed.a = 0.0f;
	} else {
		f32 speedA = ((f32)targetA - (f32)a) / (gRefreshRate * time);
		f32 speedB = ((f32)targetB - (f32)b) / (gRefreshRate * time);
		f32 speedG = ((f32)targetG - (f32)g) / (gRefreshRate * time);
		f32 speedR = ((f32)targetR - (f32)r) / (gRefreshRate * time);
		mSpeed.r   = speedR;
		mSpeed.g   = speedG;
		mSpeed.b   = speedB;
		mSpeed.a   = speedA;
	}
	if (mHideWhenDone && SizeStopped(this))
		mActive = FALSE;
}

/**
 * @note Address: 0x8003DF74
 * @note Size: 0x394
 */
// a wipe's update: it turns, sizes its hole and fades its color, and goes off once the size
// stops when it was asked to
void CScrnWipe::Update(u32 frames)
{
	if (!mActive) {
		return;
	}
	if (0.0f != mSpeedRotation) {
		mRotation = fmod(mSpeedRotation * frames + mRotation, TWO_PI);
	}
	StepScreenTransition(mWidth, mTargetWidth, mSpeedWidth, frames);
	StepScreenTransition(mHeight, mTargetHeight, mSpeedHeight, frames);
	StepScreenTransition(mColor.r, mTarget.r, mSpeed.r, frames);
	StepScreenTransition(mColor.g, mTarget.g, mSpeed.g, frames);
	StepScreenTransition(mColor.b, mTarget.b, mSpeed.b, frames);
	StepScreenTransition(mColor.a, mTarget.a, mSpeed.a, frames);
	if (mHideWhenDone && SizeStopped(this)) {
		mActive = FALSE;
	}
}

// NONMATCHING: argument load order on DrawGsCircle and vertex loop addressing in the ring strip
/**
 * @note Address: 0x8003E308
 * @note Size: 0xABC
 */
void CScrnWipe::Draw(CGs* gs, s32 mode)
{
	if (!mActive)
		return;
	BeginWipe(gs, mode);
	BeginWipeMask(gs, mColor.a);
	f32 edgeWidth = 32.0f;
	if (edgeWidth > mWidth)
		edgeWidth = mWidth;
	f32 edgeHeight = 32.0f * (mHeight / mWidth);
	if (edgeHeight > mHeight)
		edgeHeight = mHeight;

	DrawGsCircle(gs, 64, 255, 255, mX, mY, 0.0f, mWidth, mHeight, 0.0f, 0.0f, 0.0f);
	PrimVertex vertices[130];
	for (s32 i = 0; i < 65; i++) {
		PrimVertex* v = &vertices[2 * i];
		v[0].pos.x    = mX - mWidth / 2.0f * (f32)sin((TWO_PI / 64.0f) * i);
		v[0].pos.y    = mY + mHeight / 2.0f * (f32)cos((TWO_PI / 64.0f) * i);
		v[0].pos.z    = 0.0f;
		v[0].color    = 255;
		v[1].pos.x    = mX - (mWidth + edgeWidth) / 2.0f * (f32)sin((TWO_PI / 64.0f) * i);
		v[1].pos.y    = mY + (mHeight + edgeHeight) / 2.0f * (f32)cos((TWO_PI / 64.0f) * i);
		v[1].pos.z    = 0.0f;
		v[1].color    = 0;
	}
	DrawGsTriangleVertices(gs, GX_TRIANGLESTRIP, gs->mCamera->mViewMtx, vertices, 130);
	EndWipeMask(gs);
	FinishWipe(this, gs, mode);
}

/**
 * @note Address: 0x8003EDC4
 * @note Size: 0x50
 */
// a full screen tile keeps its aspect on widescreen by un-scaling the two heights
void CScrnWipeTile::SetDimensions(BOOL hideWhenDone, f32 x, f32 y, f32 width, f32 height, f32 targetWidth, f32 targetHeight, f32 time)
{
	if (mScaleToWidescreen && gGame.mAspectRatio == 1 && x == 320.0f && width == 640.0f && targetWidth == 640.0f) {
		height /= gScreenWidthScale;
		targetHeight /= gScreenWidthScale;
	}
	CScrnWipe::SetDimensions(hideWhenDone, x, y, width, height, targetWidth, targetHeight, time);
}

/**
 * @note Address: 0x8003EE14
 * @note Size: 0xC08
 */
// NONMATCHING: argument load order on DrawGsQuad only (five float loads vs retail's right-to-left order)
void CScrnWipeTile::Draw(CGs* gs, s32 mode)
{
	if (!mActive)
		return;
	BeginWipe(gs, mode);
	BeginWipeMask(gs, mColor.a);
	f32 edgeWidth = 24.0f;
	if (edgeWidth > mWidth)
		edgeWidth = mWidth;
	f32 edgeHeight = 24.0f;
	if (edgeHeight > mHeight)
		edgeHeight = mHeight;
	DrawGsQuad(gs, 255, 255, 255, 255, mX, mY, 0.0f, mWidth, mHeight, 0.0f, 0.0f, mRotation);

	Vec vertices[18] = {};
	vertices[0].x    = -mWidth / 2.0f;
	vertices[0].y    = -mHeight / 2.0f;
	vertices[1].x    = -mWidth / 2.0f - edgeWidth / 2.0f;
	vertices[1].y    = -mHeight / 2.0f - edgeHeight / 2.0f;
	vertices[2].x    = mWidth / 2.0f + edgeWidth / 2.0f;
	vertices[2].y    = -mHeight / 2.0f - edgeHeight / 2.0f;
	vertices[3].x    = -mWidth / 2.0f;
	vertices[3].y    = -mHeight / 2.0f;
	vertices[4].x    = mWidth / 2.0f;
	vertices[4].y    = -mHeight / 2.0f;
	vertices[5].x    = mWidth / 2.0f + edgeWidth / 2.0f;
	vertices[5].y    = -mHeight / 2.0f - edgeHeight / 2.0f;
	vertices[6].x    = mWidth / 2.0f + edgeWidth / 2.0f;
	vertices[6].y    = mHeight / 2.0f + edgeHeight / 2.0f;
	vertices[7].x    = mWidth / 2.0f;
	vertices[7].y    = -mHeight / 2.0f;
	vertices[8].x    = mWidth / 2.0f;
	vertices[8].y    = mHeight / 2.0f;
	vertices[9].x    = mWidth / 2.0f + edgeWidth / 2.0f;
	vertices[9].y    = mHeight / 2.0f + edgeHeight / 2.0f;
	vertices[10].x   = -mWidth / 2.0f - edgeWidth / 2.0f;
	vertices[10].y   = mHeight / 2.0f + edgeHeight / 2.0f;
	vertices[11].x   = mWidth / 2.0f;
	vertices[11].y   = mHeight / 2.0f;
	vertices[12].x   = -mWidth / 2.0f;
	vertices[12].y   = mHeight / 2.0f;
	vertices[13].x   = -mWidth / 2.0f - edgeWidth / 2.0f;
	vertices[13].y   = mHeight / 2.0f + edgeHeight / 2.0f;
	vertices[14].x   = -mWidth / 2.0f - edgeWidth / 2.0f;
	vertices[14].y   = -mHeight / 2.0f - edgeHeight / 2.0f;
	vertices[15].x   = -mWidth / 2.0f;
	vertices[15].y   = mHeight / 2.0f;
	vertices[16].x   = -mWidth / 2.0f;
	vertices[16].y   = -mHeight / 2.0f;
	vertices[17].x   = -mWidth / 2.0f - edgeWidth / 2.0f;
	vertices[17].y   = -mHeight / 2.0f - edgeHeight / 2.0f;
	u32 colors[18]   = { 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0 };
	Mtx translation, rotation, transform;
	PSMTXTrans(translation, mX, mY, 0.0f);
	PSMTXRotRad(rotation, 'z', -mRotation);
	PSMTXConcat(translation, rotation, transform);
	PSMTXMultVecArray(transform, vertices, vertices, 18);
	DrawGsColoredTrianglePrimitive(gs, GX_TRIANGLESTRIP, gs->mCamera->mViewMtx, vertices, colors, 18);
	EndWipeMask(gs);
	FinishWipe(this, gs, mode);
}

/**
 * @note Address: 0x8003FA1C
 * @note Size: 0x934
 */
void CScrnWipeTex::Draw(CGs* gs, s32 mode)
{
	if (!mActive)
		return;
	BeginWipe(gs, mode);
	BeginWipeMask(gs, mColor.a);
	gs->mCurTevStage->SetMode(GX_MODULATE);
	gs->mCurRenderState->SetZCompLoc(GX_FALSE);
	DrawGsTexturedQuad(gs, &mTex, -1, -1, -1, -1, mX, mY, 0.0f, mWidth, mHeight, 0.0f, 0.0f, mRotation);
	gs->mCurRenderState->SetZCompLoc(GX_TRUE);
	EndWipeMask(gs);
	gs->mCurTevStage->SetMode(GX_PASSCLR);
	FinishWipe(this, gs, mode);
}

/**
 * @note Address: 0x80040350
 * @note Size: 0x70C
 */
// the grid of circles the custom wipe closes: the cell size comes from the pointer
// screen's width so the count survives widescreen
void CScrnWipeCustom::Draw(CGs* gs, s32 mode)
{
	if (!mActive)
		return;
	BeginWipe(gs, mode);
	f32 count = 16.0f;
	f32 cell  = (f32)gPointerScreenWidth / count;
	for (s32 row = 0; row < (f32)gPointerScreenHeight / cell; ++row) {
		for (s32 col = 0; col < (f32)gPointerScreenWidth / cell; ++col) {
			f32 x = col * cell + cell / 2.0f;
			f32 y = row * cell + cell / 2.0f;
			f32 extra;
			if (col < count / 2.0f)
				extra = 0.2f * col;
			else
				extra = 0.2f * ((f32)gPointerScreenWidth / cell - col);
			f32 w = mWidth + mWidth * extra;
			f32 h = mHeight + mHeight * extra;
			DrawGsCircle(gs, 16, 0, 0, x, y, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
		}
	}
	FinishWipe(this, gs, mode);
}

/**
 * @note Address: 0x80040A5C
 * @note Size: 0xB4
 */
void CScrnRoboeyes::Reset()
{
	mActive = FALSE;
	mX = mY = 0.0f;
	mWidth = mHeight = 0.0f;
	mTargetWidth = mTargetHeight = 0.0f;
	mSpeedWidth = mSpeedHeight = 0.0f;
	mColor.r                   = 0.0f;
	mColor.g                   = 0.0f;
	mColor.b                   = 0.0f;
	mColor.a                   = 0.0f;
	mTarget.r                  = 0.0f;
	mTarget.g                  = 0.0f;
	mTarget.b                  = 0.0f;
	mTarget.a                  = 0.0f;
	mSpeed.r                   = 0.0f;
	mSpeed.g                   = 0.0f;
	mSpeed.b                   = 0.0f;
	mSpeed.a                   = 0.0f;
	mRotation = mSpeedRotation = 0.0f;
	mScaleToWidescreen         = FALSE;
	mAngle                     = 0.0f;
	mPhase                     = 0.0f;
	ResetLensState(430.0f, 400.0f);
}

/**
 * @note Address: 0x80040B10
 * @note Size: 0x2F8
 */
void CScrnRoboeyes::StartTransition(u8 r, u8 g, u8 b, u8 a, u8 targetR, u8 targetG, u8 targetB, f32 x, f32 y, f32 width, f32 height,
                                    f32 targetWidth, f32 targetHeight, f32 time, u8 targetA, BOOL hideWhenDone)
{
	SetDimensions(hideWhenDone, x, y, width, height, targetWidth, targetHeight, time);
	mColor.r  = r;
	mColor.g  = g;
	mColor.b  = b;
	mColor.a  = a;
	mTarget.r = targetR;
	mTarget.g = targetG;
	mTarget.b = targetB;
	mTarget.a = targetA;
	if (0.0f == time) {
		mColor.r = targetR;
		mColor.g = targetG;
		mColor.b = targetB;
		mColor.a = targetA;
		mSpeed.r = 0.0f;
		mSpeed.g = 0.0f;
		mSpeed.b = 0.0f;
		mSpeed.a = 0.0f;
	} else {
		mSpeed.Set(((f32)targetR - (f32)r) / (gRefreshRate * time), ((f32)targetG - (f32)g) / (gRefreshRate * time),
		           ((f32)targetB - (f32)b) / (gRefreshRate * time), ((f32)targetA - (f32)a) / (gRefreshRate * time));
	}
	if (mHideWhenDone && SizeStopped(this))
		mActive = FALSE;
	// a wipe that stays up starts its lenses over at its size
	if (!hideWhenDone)
		ResetLensState(width, height);
}

/**
 * @note Address: 0x80040E08
 * @note Size: 0x44
 */
// the lenses back to one eye of the given size, both open and centred
void CScrnRoboeyes::ResetLensState(f32 width, f32 height)
{
	mSeparation.value = mSeparation.target = 150.0f;
	mLeftWidth.value = mLeftWidth.target = width;
	mLeftHeight.value = mLeftHeight.target = height;
	mRightWidth.value = mRightWidth.target = width;
	mRightHeight.value = mRightHeight.target = height;
	mFocus.value = mFocus.target = 0.0f;
	mLensState                   = 0;
}

// the item an object stands for, as the GameCube XObj::GetItem
static inline s32 GetItem(const XObj* object)
{
	if (object->mAttr.mObjData != NULL) {
		return XObj::GetDataItem((UnkObjData*)object->mAttr.mObjData);
	}
	return -1;
}

static inline BOOL ProjectRoboeyesItem(XObj* object, f32* width, f32* height)
{
	f32 r = object->GetFloorXZExtent() / 2.0f;
	if (r < 1.0f)
		r = 1.0f;
	f32 h = object->GetCollisionHeight();
	if (h < 1.0f)
		h = 1.0f;
	return object->ProjectVisibleBounds(width, height, NULL, r, h);
}

// the object's last drawn bounds touch the screen
static inline bool IsOnScreen(const XObj* object)
{
	bool onScreen = false;
	if (object->mScreenBoundsValid && fpclassify(object->mScreenLeft) != FP_NAN && fpclassify(object->mScreenTop) != FP_NAN
	    && fpclassify(object->mScreenRight) != FP_NAN && fpclassify(object->mScreenBottom) != FP_NAN
	    && object->mScreenLeft <= (f32)gScreenRight && object->mScreenTop <= (f32)gScreenBottom && object->mScreenRight >= (f32)gScreenLeft
	    && object->mScreenBottom >= (f32)gScreenTop)
		onScreen = true;
	return onScreen;
}

/**
 * @note Address: 0x80040E4C
 * @note Size: 0x3DC
 */
void CScrnRoboeyes::Update(u32 frames)
{
	CScrnWipe::Update(frames);
	if (mActive) {
		mAngle += 0.02617994f * frames;
		mPhase += 0.10471976f * frames;
	}
}

/**
 * @note Address: 0x80041228
 * @note Size: 0x3DC
 */
void CScrnRoboeyes::Draw(CGs* gs, s32 mode)
{
	if (!mActive)
		return;
	// the scope follows the pointer while attachment 2 is out and rests at the middle otherwise
	if (!gGame.mHomeMenu.IsActive()) {
		if (gGame.GetPlayer()->GetAttachment() == 2) {
			mX = gWiiPointer.mPointer.x;
			mY = gWiiPointer.mPointer.y;
		} else {
			mX = gPointerScreenWidth / 2;
			mY = gPointerScreenHeight / 2;
		}
	}
	f32 x = mX, y = mY, width = mWidth, height = mHeight;
	u32 color = ((u32)mColor.r << 24) | ((u32)mColor.g << 16) | ((u32)mColor.b << 8) | (u32)mColor.a;
	SetGsChannelEnabled(gs, 0, 0);
	gs->mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gs->mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
	gs->mCurRenderState->SetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
	u32 alpha = color & 0xff;
	static f32 scanline;
	if (!gGame.mMenu.mActive) {
		if (++scanline >= 4.0f)
			scanline = 0;
	}
	gs->mCurRenderState->SetBlendMode(GX_BM_SUBTRACT, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gs->mCurRenderState->SetLineWidth(12, GX_TO_ONE);
	if (mWidth >= mTargetWidth) {
		u32 tint = 0x30303000 | alpha;
		// a variable in retail too: it stays in a register across the loop, a literal is loaded again for every line
		f32 zero = 0.0f;
		for (s32 i = 0; i < gPointerScreenHeight; i += 4.0f) {
			DrawGsLineSegment(gs, NULL, zero, i + scanline, zero, tint, gPointerScreenWidth, i + scanline, zero, tint);
		}
	}
	DrawRoboeyesItemLabels(this);
	DrawLenses(0, color, alpha, x, y, width, height);
}

/**
 * @note Address: 0x80041604
 * @note Size: 0xA74
 */
// NONMATCHING: register choices differ: radius in f31 above the hoisted constants, the object of the first
// loop in r21 above FSqrt's two strings, in-place fabs in the overlap test, and the stack slots of five
// spilled constants.
// The labels over the items the robo eyes see: a ring around each item, a line to a box with its
// icon and name, boxes pushed up where they would overlap.
extern "C" void DrawRoboeyesItemLabels(CScrnRoboeyes* eyes)
{
	if (!gGame.GetStatusFlags(0x100))
		return;
	if (gGame.mEvt.mData.mScript != NULL)
		return;
	struct Label {
		XObj* object;
		f32 distance, left, y, width;
	};
	struct {
		Label entries[64];
		u32 used, visible;
	} work;
	work.used    = 0;
	work.visible = 0;
	for (s32 i = 0; i < gGame.mXObjs.mPools[8].mUsed; ++i) {
		XObj* object = gGame.mXObjs.mPools[8].Get(i);
		if (!(object->mStatus.mFlags & 1) || !(object->mStatus.mFlags & 0x10000))
			continue;
		if (!GetItemFlagsMasked(GetItem(object), 2) || (object->mStatus.mFlags & 0x0400000000000000ULL))
			continue;
		if (object->mBaseMtxPtr != NULL || !(object->mStatus.mFlags & 0x100000000ULL))
			continue;
		f32 radius, height;
		if (ProjectRoboeyesItem(object, &radius, &height)) {
			work.entries[work.visible].object = object;
			Vec offset                        = { 0, 0, 0 };
			f32 x, y;
			object->ProjectOffsetToScreen(&offset, &x, &y, NULL, NULL);
			y -= radius / 2.0f;
			f32 dx = (f32)(gPointerScreenWidth / 2) - x, dy = (f32)(gPointerScreenHeight / 2) - y;
			work.entries[work.visible].distance = nw4r::math::FSqrt(dx * dx + dy * dy);
			work.visible++;
		}
	}
	f32 size = 20.0f;
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gGame.mGs.mCurRenderState->SetLineWidth(12, GX_TO_ONE);
	const u32 gold = 0xffb628ff;
	f32 radius;
	for (s32 pass = 0; pass < 2; ++pass) {
		for (u32 i = 0; i < work.visible; ++i) {
			XObj* object = work.entries[i].object;
			if (!IsOnScreen(object))
				continue;
			f32 boundsLeft = object->mScreenLeft, boundsRight = object->mScreenRight;
			f32 boundsTop = object->mScreenTop, boundsBottom = object->mScreenBottom;
			f32 boundsWidth = boundsRight - boundsLeft, boundsHeight = boundsBottom - boundsTop;
			f32 x, y, startX, startY, endX, right, endY, left, width;
			x = boundsLeft + boundsWidth / 2.0f;
			y = boundsTop + boundsHeight / 2.0f;
			// half the mean of the two sides
			radius           = (boundsWidth + (boundsHeight - boundsWidth) / 2.0f) / 2.0f;
			const char* name = GetItemName(GetItem(object));
			width            = 32.0f + MeasureGameTextWidth(&gGame.mGs, name, TRUE, size);
			f32 angle        = 2.3561945f;
			startX           = x + radius * std::sinf(angle);
			startY           = y + radius * std::cosf(angle);
			endX             = x + 1.7f * radius * std::sinf(angle);
			endY             = y + 1.7f * radius * std::cosf(angle);
			left             = endX;
			right            = endX + width;
			for (u32 j = 0; j < work.used; ++j) {
				const Label& prior = work.entries[j];
				f32 dy = endY - prior.y, dx = left - prior.left;
				dy        = nw4r::math::FAbs(dy);
				dx        = nw4r::math::FAbs(dx);
				f32 reach = left > prior.left ? prior.width : width;
				if (dy < 32.0f && dx < reach) {
					endY = prior.y - 33.0f;
					if (left == right) {
						endX  = startX - nw4r::math::FAbs(endY - startY) / 2.0f;
						right = endX - width;
						left  = right;
					} else {
						endX  = startX + nw4r::math::FAbs(endY - startY) / 2.0f;
						left  = endX;
						right = endX + width;
					}
					// moved above that label, so test against every placed label again
					j = -1;
				}
			}
			work.entries[work.used].y     = endY;
			work.entries[work.used].left  = left;
			work.entries[work.used].width = width;
			work.used++;
			if (pass == 0) {
				// the ring breathes with mPhase; its teeth reach out a fifth further
				f32 segments = 16.0f;
				f32 inner    = radius + .1f * radius * std::sinf(eyes->mPhase);
				radius       = 1.2f * inner;
				for (s32 k = 0; (f32)k < segments; ++k) {
					f32 outerAngle = TWO_PI / segments * k + eyes->mAngle, innerAngle = TWO_PI / segments * (k + 1) + eyes->mAngle;
					f32 x0 = x + radius * std::sinf(outerAngle), y0 = y + radius * std::cosf(outerAngle);
					f32 x1 = x + inner * std::sinf(innerAngle), y1 = y + inner * std::cosf(innerAngle);
					DrawGsLineSegment(&gGame.mGs, NULL, x0, y0, 0, gold, x1, y1, 0, gold);
				}
				DrawGsLineSegment(&gGame.mGs, NULL, startX, startY, 0, gold, endX, endY, 0, gold);
			}
			if (pass == 1) {
				DrawHudRoundedRectangle(160, left + width / 2.0f, endY - 16.0f, width, 16.0f, 1.0f, 1.0f);
				DrawGsLineSegment(&gGame.mGs, NULL, endX, endY, 0, gold, right, endY, 0, gold);
				s32 icon  = GetItemIconTextureIndex(GetItem(object));
				CTpl& tpl = gGame.mTpl;
				tpl.mTex.Init(&tpl.mPalette->descriptorArray[icon], 0);
				CTexObj tex = tpl.mTex;
				gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
				DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, 16.0f + left, endY - 16.0f, 0, 32.0f, 32.0f, 0, 0, 0);
				gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
				DrawGsProportionalTextFormat(&gGame.mGs, -1, name, 32.0f + left, (endY - size) - (32.0f - size) / 2.0f, 0, size, size);
			}
		}
		work.used = 0;
	}
	gGame.mGs.mCurRenderState->SetLineWidth(12, GX_TO_ONE);
}

/**
 * @note Address: 0x80042078
 * @note Size: 0xBDC
 */
// NONMATCHING: color and the color & ~0xff the tick loops share sit in r29 and r28 in retail and
// the other way round here; everything else is retail's
// mLensState 0: lenses apart at full size until attachment 2 is out, 1: they slide together, 2: the right
// lens shrinks to a half and the left to a sixth until it is put away, 3: back to full size, 4: apart again.
// single draws the left lens alone, already merged, without its trail
void CScrnRoboeyes::DrawLenses(u32 single, u32 color, u32 alpha, f32 x, f32 y, f32 width, f32 height)
{
	if (gGame.mMenu.mActive)
		return;
	gGame.mGs.mCurRenderState->SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	gGame.mGs.mCurRenderState->SetLineWidth(12, GX_TO_ONE);
	static f32 trail[10];
	if (!gGame.mHomeMenu.IsActive()) {
		for (s32 i = 9; i > 0; --i)
			trail[i] = trail[i - 1];
		trail[0] = mRotation;
	}
	if (gGame.GetPlayer()->GetAttachment() == 2) {
		f32 fade;
		if (gGame.mPointer.mScopeTimer > 0.0f) {
			if (gGame.mPointer.mScopeTimer >= 5.0f)
				fade = 0.0f;
			else
				fade = std::sinf(HALF_PI * (1.0f - (f32)fmod(gGame.mPointer.mScopeTimer, 1.0)));
		} else {
			fade = 1.0f;
		}
		alpha = (u32)((f32)alpha * fade);
		color = (color & ~0xffU) | alpha;
	}
	if (single == 1) {
		mLensState        = 2;
		mSeparation.value = mSeparation.target = 0.0f;
	}
	if (!gGame.mHomeMenu.IsActive()) {
		switch (mLensState) {
		case 0:
			mLeftWidth.target   = width;
			mLeftHeight.target  = height;
			mRightWidth.target  = width;
			mRightHeight.target = height;
			if (gGame.GetPlayer()->GetAttachment() == 2) {
				mLensState        = 1;
				mSeparation.value = mSeparation.target = 0.0f;
				mLeftWidth.value = mLeftWidth.target = width / 6.0f;
				mLeftHeight.value = mLeftHeight.target = height / 6.0f;
			}
			break;
		case 1:
			mSeparation.target = 0.0f;
			if (mSeparation.value <= 0.1f) {
				mLensState    = 2;
				mFocus.target = 120.0f;
			}
			break;
		case 2:
			mLeftWidth.target   = width / 6.0f;
			mLeftHeight.target  = height / 6.0f;
			mRightWidth.target  = width / 2.0f;
			mRightHeight.target = height / 2.0f;
			if (gGame.GetPlayer()->GetAttachment() != 2) {
				mLensState    = 3;
				mFocus.target = 0.0f;
			}
			break;
		case 3:
			mLeftWidth.target   = width;
			mLeftHeight.target  = height;
			mRightWidth.target  = width;
			mRightHeight.target = height;
			if (mLeftWidth.value >= width - 1.0f)
				mLensState = 4;
			break;
		case 4:
			mSeparation.target = 150.0f;
			if (mSeparation.value >= 149.0f) {
				mSeparation.value = 150.0f;
				mLensState        = 0;
			}
			break;
		}
		// the lenses never close slower than 12 a frame
		f32 step = nw4r::math::FAbs((mSeparation.target - mSeparation.value) / 2.0f);
		if (step < 12.0f)
			step = 12.0f;
		ApproachHudValue(&mSeparation.value, &mSeparation.target, step);
		ApproachHudValue(&mLeftWidth.value, &mLeftWidth.target, nw4r::math::FAbs((mLeftWidth.target - mLeftWidth.value) / 2.0f));
		ApproachHudValue(&mLeftHeight.value, &mLeftHeight.target, nw4r::math::FAbs((mLeftHeight.target - mLeftHeight.value) / 2.0f));
		ApproachHudValue(&mFocus.value, &mFocus.target, nw4r::math::FAbs((mFocus.target - mFocus.value) / 2.0f));
		ApproachHudValue(&mRightWidth.value, &mRightWidth.target, nw4r::math::FAbs((mRightWidth.target - mRightWidth.value) / 2.0f));
		ApproachHudValue(&mRightHeight.value, &mRightHeight.target, nw4r::math::FAbs((mRightHeight.target - mRightHeight.value) / 2.0f));
	}
	f32 offset = mSeparation.value;
	f32 lrx = .6f * (mLeftWidth.value / 2.0f), lry = .6f * (mLeftHeight.value / 2.0f);
	f32 rx = .6f * (mRightWidth.value / 2.0f), ry = .6f * (mRightHeight.value / 2.0f);
	Vec points[65];
	// the left lens: its ring, then the tick marks at the last rotations, each fainter than the one before
	f32 cx = x - offset;
	for (s32 i = 0; i < 65; ++i) {
		f32 sx = std::sinf(.09817477f * i), cy = std::cosf(.09817477f * i);
		points[i].x = sx * lrx + cx;
		points[i].y = cy * lry + y;
		points[i].z = 0;
	}
	DrawGsLineStrip(&gGame.mGs, points, color, 65);
	u32 trailColor = color;
	// a single lens shows the current rotation only
	s32 count = single == 0 ? 10 : 1;
	for (s32 i = 0; i < count; ++i) {
		for (s32 j = 0; j < 5; ++j) {
			f32 sx = std::sinf(HALF_PI * j + trail[i]), cy = std::cosf(HALF_PI * j + trail[i]);
			f32 x0 = sx * lrx + cx, x1 = sx * (lrx - 10.0f) + cx;
			f32 y0 = cy * lry + y, y1 = cy * (lry - 10.0f) + y;
			DrawGsLineSegment(&gGame.mGs, NULL, x0, y0, 0, trailColor, x1, y1, 0, trailColor);
		}
		trailColor = (color & ~0xffU) | (u8)(s32)(0.5f * ((f32)alpha * (10 - i) / 10.0f));
	}
	if (single == 0) {
		// the right lens turns the other way
		f32 rcx = x + offset;
		for (s32 i = 0; i < 65; ++i) {
			f32 sx = std::sinf(.09817477f * i), cy = std::cosf(.09817477f * i);
			points[i].x = sx * rx + rcx;
			points[i].y = cy * ry + y;
			points[i].z = 0;
		}
		DrawGsLineStrip(&gGame.mGs, points, color, 65);
		trailColor = color;
		for (s32 i = 0; i < 10; ++i) {
			for (s32 j = 0; j < 5; ++j) {
				f32 sx = std::sinf(HALF_PI * j + -trail[i]), cy = std::cosf(HALF_PI * j + -trail[i]);
				f32 x0 = sx * rx + rcx, x1 = sx * (rx - 10.0f) + rcx;
				f32 y0 = cy * ry + y, y1 = cy * (ry - 10.0f) + y;
				DrawGsLineSegment(&gGame.mGs, NULL, x0, y0, 0, trailColor, x1, y1, 0, trailColor);
			}
			trailColor = (color & ~0xffU) | (u8)(s32)(0.5f * ((f32)alpha * (10 - i) / 10.0f));
		}
		if (mLensState == 2) {
			CTexObj tex;
			static s32 frame;
			if (!gGame.mHomeMenu.IsActive())
				++frame;
			u32 tint = 0xffffff00 | alpha;
			for (s32 i = 0; i < 4; ++i) {
				f32 a      = HALF_PI * i;
				f32 pulse  = 3.0f * std::sinf(DEG2RAD * ((frame * 24) % 360));
				f32 radius = rx + pulse;
				f32 px     = radius * std::sinf(a) + x;
				f32 py     = radius * std::cosf(a) + y;
				gGame.mGs.mCurTevStage->SetMode(GX_MODULATE);
				CTpl& tpl = gGame.mTpl;
				tpl.mTex.Init(&tpl.mPalette->descriptorArray[129], 0);
				tex    = tpl.mTex;
				width  = 1.4f * (1.1f * GXGetTexObjWidth(&tex));
				height = 1.4f * GXGetTexObjHeight(&tex);
				DrawGsTexturedQuad(&gGame.mGs, &tex, tint, tint, tint, tint, px, py, 0, width, height, 0, 0, a);
				gGame.mGs.mCurTevStage->SetMode(GX_PASSCLR);
			}
		}
	}
	gGame.mGs.mCurRenderState->SetLineWidth(12, GX_TO_ONE);
}
