#ifndef _GAME_XACTPOPPERCHARGE_H
#define _GAME_XACTPOPPERCHARGE_H

#include "game/xact.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/csound.h"

inline void XActPopperCharge::Reset()
{
	mActive = FALSE;
	mAmount = 0.0f;
	if (mGen != NULL) {
		((CParticle*)lbl_8025C400.mParticle)->Kill(mGen);
		mGen = NULL;
	}
	if (mChargeGen != NULL) {
		((CParticle*)lbl_8025C400.mParticle)->Kill(mChargeGen);
		mChargeGen = NULL;
	}
	CSound* sound = (CSound*)&lbl_8025C400.mSound;
	fn_8001E660(sound, 0x186);
	fn_8001E660(sound, 0x18B);
}

#endif
