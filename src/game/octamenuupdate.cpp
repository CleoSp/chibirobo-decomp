#include "game/cgame.h"
#include "game/csound.h"
#include "game/gmath.h"
#include "game/video.h"
#include "game/xchr.h"

extern "C" {
#include <sysdolphin/controller.h>
}

#if defined(VERSION_JP)
extern "C" const f32 lbl_8022704C[9];
extern "C" const f32 lbl_80227070[9];
#else
extern "C" const f32 lbl_802279E4[9];
extern "C" const f32 lbl_80227A08[9];
#endif

/**
 * @note Address: 0x8009B11C
 * @note Size: 0x8C4
 */
extern "C" void fn_8009B11C(OctaMenu* ring, u32 frames)
{
#if defined(VERSION_PAL)
	const f32 fastFade  = 1.0f / (0.18f * FRAME_RATE);
	const f32 slowFade  = 1.0f / (0.25f * FRAME_RATE);
	const f32 glowStep  = 1.0f / (0.35f * FRAME_RATE);
	const f32 pulseStep = 1.0f / (0.30f * FRAME_RATE);
	const f32 labelStep = 1.0f / (0.20f * FRAME_RATE);
#else
	const f32 fastFade  = 0.09259259f;
	const f32 slowFade  = 0.06666667f;
	const f32 glowStep  = 0.04761905f;
	const f32 pulseStep = 0.055555556f;
	const f32 labelStep = 0.083333336f;
#endif
	const bool alternateLayout = ring->mMenuType == 3;
	const f32 frameCount       = frames;
	if (ring->mFocus) {
		const f32 visibility = alternateLayout ? 1.0f : 0.7f;
		const f32 rate       = alternateLayout ? fastFade : slowFade;
		if (ring->mVisibility < visibility) {
			ring->mVisibility += rate * frameCount;
			if (ring->mVisibility >= visibility)
				ring->mVisibility = visibility;
		} else if (ring->mVisibility > visibility) {
			ring->mVisibility -= rate * frameCount;
			if (ring->mVisibility <= visibility)
				ring->mVisibility = visibility;
		}

		if (ring->_0C < 1.0f) {
			if (alternateLayout) {
				ring->_0C = 1.0f;
			} else {
				ring->_0C += glowStep * frameCount;
				if (ring->_0C >= 1.0f)
					ring->_0C = 1.0f;
			}
		}
	} else {
		if (ring->mOpen > 0) {
			if (ring->mVisibility < 1.0f) {
				ring->mVisibility += fastFade * frameCount;
				if (ring->mVisibility >= 1.0f)
					ring->mVisibility = 1.0f;
			}
		} else if (ring->mOpen < 0) {
			if (ring->mVisibility > 0.0f) {
				ring->mVisibility -= (alternateLayout ? fastFade : slowFade) * frameCount;
				if (ring->mVisibility <= 0.0f)
					ring->mVisibility = 0.0f;
			}
			if (ring->mVisibility == 0.0f)
				ring->vf18();
		}

		if (ring->_0C > 0.0f) {
			if (alternateLayout) {
				ring->_0C = 0.0f;
			} else {
				ring->_0C -= glowStep * frameCount;
				if (ring->_0C <= 0.0f)
					ring->_0C = 0.0f;
			}
		}
	}

	if (ring->mVisibility > 0.0f) {
		const f32 normalRadialStep   = 0.02f * frameCount;
		const f32 inactiveRadialStep = 0.01f * frameCount;
		const f32 selectedRadialStep = 0.03f * frameCount;
		const f32 spin               = (8.0f * DEG2RAD) * frameCount;
		const f32 tilt               = (3.0f * DEG2RAD) * frameCount;
		for (s32 i = 0; i < (s32)ARRAY_SIZE(ring->mItems); ++i) {
			OctaMenuItem& item = ring->mItems[i];
			f32 radius;
			f32 radialStep;
			if (ring->mFocus) {
				radius     = alternateLayout ? 0.4f : 0.3f;
				radialStep = alternateLayout ? normalRadialStep : inactiveRadialStep;
			} else {
				const bool selected = i == ring->mCursorIndex;
				item._08 += spin;
				item._0C += tilt;
				if (alternateLayout) {
					item.mIconScale = selected ? 0.5f : 0.4f;
					continue;
				}
				radius     = selected ? 0.7f : 0.5f;
				radialStep = selected ? selectedRadialStep : normalRadialStep;
			}
			if (item.mIconScale < radius) {
				item.mIconScale += radialStep;
				if (item.mIconScale > radius)
					item.mIconScale = radius;
			} else if (item.mIconScale > radius) {
				item.mIconScale -= radialStep;
				if (item.mIconScale < radius)
					item.mIconScale = radius;
			}
		}

		ring->mPulsePhase += pulseStep * frameCount;
		if (ring->mPulsePhase >= 2.0f)
			ring->mPulsePhase = (f32)fmod(ring->mPulsePhase, 2.0);
	}

	if (ring->mVisibility > 0.0f) {
		const f32 wobbleStep   = (5.0f * DEG2RAD) * frameCount;
		const f32 rotationStep = (3.0f * DEG2RAD) * frameCount;
		for (s32 i = 0; i < (s32)ARRAY_SIZE(ring->mLabelGlyphs); ++i) {
			ring->mLabelGlyphs[i].mWobblePhase += wobbleStep;
			ring->mLabelGlyphs[i].mRotationPhase += rotationStep;
		}
	}

	if (ring->mOpen > 0) {
		ring->mOpen = 2;
		if (ring->mVisibility >= 0.5f) {
			for (s32 i = 0; i < (s32)ARRAY_SIZE(ring->mItems); ++i) {
				f32& labelFade = ring->mItems[i].mLabelFade;
				if (i == ring->mCursorIndex) {
#if defined(VERSION_PAL)
					// PAL rounds the frame step and the fade together.
					labelFade = __fmadds(labelStep, frameCount, labelFade);
#else
					const f32 increase = labelStep * frameCount;
					labelFade          = increase + labelFade;
#endif
					if (labelFade >= 1.0f)
						labelFade = 1.0f;
				} else if (alternateLayout) {
					labelFade = 0.0f;
				} else {
#if defined(VERSION_PAL)
					labelFade = __fnmsubs(slowFade, frameCount, labelFade);
#else
					labelFade -= slowFade * frameCount;
#endif
					if (labelFade <= 0.0f)
						labelFade = 0.0f;
				}
			}
		}
	} else if (ring->mOpen < 0) {
		for (s32 i = 0; i < (s32)ARRAY_SIZE(ring->mItems); ++i) {
			f32& labelFade = ring->mItems[i].mLabelFade;
#if defined(VERSION_PAL)
			labelFade = __fnmsubs(slowFade, frameCount, labelFade);
#else
			labelFade -= slowFade * frameCount;
#endif
			if (labelFade <= 0.0f)
				labelFade = 0.0f;
		}
	}
}

/**
 * @note Address: 0x8009B9E0
 * @note Size: 0x438
 */
extern "C" s32 fn_8009B9E0(OctaMenu* ring, BOOL readPad)
{
	if (ring->mOpen <= 0 || ring->mFocus != 0)
		return 0;

	CSound* sound = (CSound*)&lbl_8025C400.mSound;
	CPad pad(0);
	s32 selection = ring->mCursorIndex;
	if (ring->mMenuType == 3) {
		const u32 direction = readPad ? pad.mPad->mDirRepeat : 0;
		if (direction & HSD_PAD_DPADLEFT) {
			if (--ring->mScrollStart < 0)
				ring->mScrollStart = 6;
			fn_8001E904(sound, 0x87, 255);
		} else if (direction & HSD_PAD_DPADRIGHT) {
			if (++ring->mScrollStart >= 7)
				ring->mScrollStart = 0;
			fn_8001E904(sound, 0x87, 255);
		}

		if (ring->mFocus != 0) {
			ring->mCursorIndex = -1;
			selection          = -1;
		} else {
			selection          = (ring->mScrollStart + 3) % 7;
			ring->mCursorIndex = selection;
		}
	} else {
		const u32 stickDirections = HSD_PAD_STICK_UP | HSD_PAD_STICK_DOWN | HSD_PAD_STICK_LEFT | HSD_PAD_STICK_RIGHT;
		const u32 direction       = readPad ? pad.mPad->mButton & stickDirections : 0;
		if (direction == (HSD_PAD_STICK_UP | HSD_PAD_STICK_LEFT))
			selection = 0;
		else if (direction == HSD_PAD_STICK_UP)
			selection = 1;
		else if (direction == (HSD_PAD_STICK_UP | HSD_PAD_STICK_RIGHT))
			selection = 2;
		else if (direction == HSD_PAD_STICK_RIGHT)
			selection = 3;
		else if (direction == (HSD_PAD_STICK_DOWN | HSD_PAD_STICK_RIGHT))
			selection = 4;
		else if (direction == HSD_PAD_STICK_DOWN)
			selection = 5;
		else if (direction == (HSD_PAD_STICK_DOWN | HSD_PAD_STICK_LEFT))
			selection = 6;
		else if (direction == HSD_PAD_STICK_LEFT)
			selection = 7;

#if defined(VERSION_JP)
		const f32* const neckAngles = lbl_8022704C;
		const f32* const headAngles = lbl_80227070;
#else
		const f32* const neckAngles = lbl_802279E4;
		const f32* const headAngles = lbl_80227A08;
#endif
		CJointRot& neck = ring->mChr->mJointRot[1];
		neck.mMode      = 1;
		neck.mTarget    = DEG2RAD * neckAngles[selection + 1];
		CJointRot& head = ring->mChr->mJointRot[2];
		head.mMode      = 1;
		if (__fpclassifyf(ring->mHeadTurnOverride) == FP_NAN)
			head.mTarget = -1.52f + DEG2RAD * headAngles[selection + 1];
		else
			head.mTarget = ring->mHeadTurnOverride;
	}

	if (ring->mCursorIndex != selection)
		fn_8001E904(sound, 0x87, 255);
	ring->mCursorIndex = selection;

	if (readPad && ring->mVisibility >= 1.0f) {
		const u32 trigger = pad.mPad->mTrigger;
		if (trigger & PAD_BUTTON_A) {
			if (ring->mCursorIndex < 0 || ring->mItems[ring->mCursorIndex].mAvailable == 0) {
				fn_8001E904(sound, 0x85, 255);
				return 0;
			}
			ring->ConfirmSelection();
			XActPopper& popper = ring->mChr->mPopper;
			for (s32 i = 0; i < (s32)ARRAY_SIZE(popper.mShot); ++i)
				fn_800C2D18(&popper.mShot[i]);
			return 1;
		}
		if (trigger & PAD_BUTTON_B)
			return -1;
	}
	return 0;
}
