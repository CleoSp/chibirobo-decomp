#include "game/wii/xobjflags.h" // first: its AnimSfx needs the real nw4r::math, ahead of xobj.h's shim
#include "game/wii/xobj.h"
#include "game/wii/animsfx.h"
#include "game/wii/cgame.h"
#include "game/wii/csound.h"

extern const AnimSfxEvent lbl_80307DA8[]; // the kind 0x1D2 sound objects' event table

/**
 * @note Address: 0x801141C0
 * @note Size: 0x3C
 */
void XObjSound::InitializeObject()
{
	XObj::InitializeObject();
	mAnimSfx.Init(this, NULL);
}

/**
 * @note Address: 0x801141FC
 * @note Size: 0x70
 */
void XObjSound::ResetObjectState()
{
	XObj::ResetObjectState();
	_A04 = 0;
	_A08 = 0;
	switch (GetKind()) {
	case 0x1D2: // the kind carries its own event table
		mAnimSfx.Init(this, (AnimSfxEvent*)lbl_80307DA8);
		break;
	}
}

/**
 * @note Address: 0x8011426C
 * @note Size: 0x54
 */
void XObjSound::UpdateObject(u32 frames)
{
	XObj::UpdateObject(frames);
	SoundUpdate(GetAnimFrame());
}

/**
 * @note Address: 0x801142C0
 * @note Size: 0xB0
 */
void XObjSound::SoundUpdate(f32 frame)
{
	if ((mStatus.mFlags & 1) && (mStatus.mFlags & 0x10000)) {
		f32 volume = GetSoundVolumeAtPosition(&gGame.mSound, GetPos(), 0);
		mAnimSfx.Update(GetAnimId(), frame, volume);
	}
}

/**
 * @note Address: 0x80114370
 * @note Size: 0x14
 */
void XObjSound::ResumeSounds(f32 fade)
{
	mAnimSfx.Resume(fade);
}

/**
 * @note Address: 0x80114384
 * @note Size: 0x14
 */
void XObjSound::PauseSounds(f32 fade)
{
	mAnimSfx.Pause(fade);
}
