#include "game/xobjflags.h"
#include "game/xobjhbox.h"
#include "game/cgame.h"
#include "game/cgs.h"
#include <math.h>
#include <stdlib.h>
#include "game/gmath.h"
#include "game/csound.h"
#include "game/globals.h"
#include "game/stagedata.h"
#include "game/evt.h"
#include "game/xchr.h"

extern "C" {
#include <sysdolphin/axdriver.h>
}

/**
 * @note Address: 0x800DF9A0
 * @note Size: 0x184
 */
extern "C" void fn_800DF9A0(XObjDust* dust)
{
	fn_800928E8(dust);
	if (dust->GetObjFlags() & 1) {
		dust->mBaseY        = dust->mMoveTranslate.y;
		dust->mPhase        = fmod((f32)rand(), TWO_PI);
		dust->mPhaseStep    = (rand() % 200 + 200) / 10000.0f;
		dust->mBouncePhase  = 0.0f;
		dust->mBounceHeight = 0.0f;
		dust->mHeading      = NAN;
		dust->mSpeed        = 0.0f;
		dust->mFade         = 1.0f;
	}
	dust->mEventId  = -1;
	dust->mEventArg = -1;
	dust->mMatAnim  = NULL;
	if (dust->mJObj != NULL && (dust->mStatus.mFlags & 0x1000ULL)) {
		UnkStageObj* placement = dust->mCoord._00;
		dust->SetAnim(placement->_30, TRUE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
	}
}
