#include "game/pointptcl.h"

/**
 * @note Address: 0x80095AD8
 * @note Size: 0x1F8
 */
void StartPointParticles(PointPtcl* effect, s32 type, s32 amount)
{
	effect->mType   = type;
	effect->mState  = 1;
	effect->mAmount = amount;
	switch (effect->mType) {
	case POINT_PARTICLE_EXPERIENCE:
		effect->mPrimaryColor   = amount >= 0 ? 0xCECEFF00 : 0xFF000000;
		effect->mSecondaryColor = amount >= 0 ? 0xE037EE00 : 0xFF000000;
		effect->mParticleCount  = __abs(amount);
		if (effect->mParticleCount > 40) {
			effect->mParticleCount = 40;
		}
		for (s32 i = 0; i < effect->mParticleCount; ++i) {
			effect->mParticles[i].mState = -1;
		}
		break;
	case POINT_PARTICLE_MONEY:
		effect->mPrimaryColor   = amount >= 0 ? 0xEFEBC500 : 0xFF000000;
		effect->mSecondaryColor = amount >= 0 ? 0xEDA83600 : 0xFF000000;
		effect->mParticleCount  = __abs(amount);
		if (effect->mParticleCount > 40) {
			effect->mParticleCount = 40;
		}
		for (s32 i = 0; i < effect->mParticleCount; ++i) {
			effect->mParticles[i].mState = -2;
		}
		break;
	case POINT_PARTICLE_SCRAP:
		effect->mPrimaryColor   = amount >= 0 ? 0xCECEFF00 : 0xFF000000;
		effect->mSecondaryColor = amount >= 0 ? 0x5959FF00 : 0xFF000000;
		effect->mParticleCount  = __abs(amount);
		if (effect->mParticleCount > 40) {
			effect->mParticleCount = 40;
		}
		for (s32 i = 0; i < effect->mParticleCount; ++i) {
			effect->mParticles[i].mState = -3;
		}
		break;
	default:
		effect->mPrimaryColor   = 0xFFFFFF00;
		effect->mSecondaryColor = 0xFFFFFF00;
		effect->mParticleCount  = 40;
		for (s32 i = 0; i < effect->mParticleCount; ++i) {
			effect->mParticles[i].mState = 5;
		}
		break;
	}
}
