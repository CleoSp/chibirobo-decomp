#include "game/cgame.h"
#include "game/infoscrn.h"
#include "game/pointptcl.h"
#include "game/xchr.h"

/**
 * @note Address: 0x800DCFCC
 * @note Size: 0x78
 */
extern "C" void AddPlayerScrap(Params* stats, s32 delta)
{
	stats->mScrap += delta;
	if (stats->mScrap < 0) {
		stats->mScrap = 0;
	}
	if (stats->mScrap > 99999) {
		stats->mScrap = 99999;
	}
	if (delta != 0) {
		SpawnPlayerPointParticles(lbl_8025C400.mPlayer, POINT_PARTICLE_SCRAP, delta);
	}
}

/**
 * @note Address: 0x800DD044
 * @note Size: 0x78
 */
extern "C" void AdjustPlayerMoney(Params* stats, s32 delta)
{
	stats->mMoney += delta;
	if (stats->mMoney < 0) {
		stats->mMoney = 0;
	}
	if (stats->mMoney > 99999) {
		stats->mMoney = 99999;
	}
	if (delta != 0) {
		SpawnPlayerPointParticles(lbl_8025C400.mPlayer, POINT_PARTICLE_MONEY, delta);
	}
}

/**
 * @note Address: 0x800DD0BC
 * @note Size: 0x3C
 */
extern "C" void AddPlayerRank(Params* stats, s32 delta)
{
	stats->mRank += delta;
	if (stats->mRank < 1) {
		stats->mRank = 1;
	}
	if (stats->mRank > 1000000) {
		stats->mRank = 1000000;
	}
}

/**
 * @note Address: 0x800DD0F8
 * @note Size: 0xA0
 */
extern "C" void AdjustPlayerLevel(Params* stats, s32 delta)
{
	stats->mLevel += delta;
	if (stats->mLevel < 0) {
		stats->mLevel = 0;
	}
	if (stats->mLevel > 30) {
		stats->mLevel = 30;
	}
	if (delta != 0) {
		InfoScrn_OnPlayerLevelChanged((InfoScrn*)lbl_8025C400.mInfoScrn, stats->mLevel + 1);
		SpawnPlayerPointParticles(lbl_8025C400.mPlayer, POINT_PARTICLE_LEVEL, stats->mLevel + 1);
	}
}

/**
 * @note Address: 0x800DD198
 * @note Size: 0x9C
 */
extern "C" void AdjustPlayerExperience(Params* stats, s32 delta)
{
	stats->mExperience += delta;
	if (stats->mExperience < 0) {
		stats->mExperience = 0;
	}
	if (stats->mExperience > 99999) {
		stats->mExperience = 99999;
	}
	if (delta != 0) {
		InfoScrn_OnPlayerExperienceChanged((InfoScrn*)lbl_8025C400.mInfoScrn, delta);
		SpawnPlayerPointParticles(lbl_8025C400.mPlayer, POINT_PARTICLE_EXPERIENCE, delta);
	}
}
