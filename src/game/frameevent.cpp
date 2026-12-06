#include "game/cgame.h"
#include "game/csound.h"
#include "game/frameevent.h"

// stop once the sound is playing
/**
 * @note Address: 0x800A8454
 * @note Size: 0x40
 */
extern "C" s32 FrameSoundStopIfPlaying(const u32*, const FrameEventTime*, const FrameEvent* event)
{
	return fn_8001E6C8((CSound*)&lbl_8025C400.mSound, event->mId) ? -1 : 0;
}

// start while the sound isn't playing
/**
 * @note Address: 0x800A8494
 * @note Size: 0x3C
 */
extern "C" s32 FrameSoundStartIfSilent(const u32*, const FrameEventTime*, const FrameEvent* event)
{
	return fn_8001E6C8((CSound*)&lbl_8025C400.mSound, event->mId) ? 0 : 1;
}

// keep the sound playing inside the window only
/**
 * @note Address: 0x800A84D0
 * @note Size: 0x90
 */
extern "C" s32 FrameSoundWhileInWindow(const u32*, const FrameEventTime* time, const FrameEvent* event)
{
	if (event->mStart <= time->mFrame && time->mFrame < event->mEnd) {
		if (!fn_8001E6C8((CSound*)&lbl_8025C400.mSound, event->mId))
			return 1;
	} else {
		if (fn_8001E6C8((CSound*)&lbl_8025C400.mSound, event->mId))
			return -1;
	}
	return 0;
}

// keep the sound playing until the anim ends
/**
 * @note Address: 0x800A8560
 * @note Size: 0x7C
 */
extern "C" s32 FrameSoundUntilAnimEnd(const u32* aobjFlags, const FrameEventTime*, const FrameEvent* event)
{
	const u32 noAnimation = 1 << 30;
	const u32 rewound     = 1 << 26;
	if (*aobjFlags & (noAnimation | rewound)) {
		if (fn_8001E6C8((CSound*)&lbl_8025C400.mSound, event->mId))
			return -1;
	} else {
		if (!fn_8001E6C8((CSound*)&lbl_8025C400.mSound, event->mId))
			return 1;
	}
	return 0;
}

// fires on the frame it crosses mStart or mEnd, a loop back counts as crossing
/**
 * @note Address: 0x800A85DC
 * @note Size: 0x64
 */
extern "C" s32 FrameSoundOnEitherBoundary(const u32*, const FrameEventTime* time, const FrameEvent* event)
{
	if (((time->mLastFrame < event->mStart || time->mLastFrame > time->mFrame) && time->mFrame >= event->mStart)
	    || ((time->mLastFrame < event->mEnd || time->mLastFrame > time->mFrame) && time->mFrame >= event->mEnd))
		return 1;
	return 0;
}

// fires on the frame it crosses mStart
/**
 * @note Address: 0x800A8640
 * @note Size: 0x3C
 */
extern "C" s32 FrameSoundOnStartFrame(const u32*, const FrameEventTime* time, const FrameEvent* event)
{
	if ((time->mLastFrame < event->mStart || time->mLastFrame > time->mFrame) && time->mFrame >= event->mStart)
		return 1;
	return 0;
}
