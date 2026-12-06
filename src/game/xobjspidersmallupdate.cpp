#include "game/xobjspidersmall.h"
#include "game/cgame.h"
#include "game/hsd_jobj.h"
#include "game/infoscrn.h"
#include "game/stagedata.h"
#include "game/xchr.h"

#include <math.h>

extern "C" {
extern u32 lbl_8065B2C8;
s32 fn_80034E4C(s16 id);
void fn_800FD5E0(XObjSpiderSmall* spider, u32 frames);
void fn_800F4F48(XObjSpiderSmallFx* effect, u8 slot, u32 frames, s32 unused);
}

namespace {
enum MusicState {
	MUSIC_IDLE,
	MUSIC_PLAYING,
	MUSIC_WAITING_FOR_AREA_EXIT,
};

const s32 SPYDOR_TRACK         = (s32)0xFFFF000C;
const s16 SPYDOR_MUSIC_ITEM_ID = 0x9E;
const u32 SMALL_SPIDER_POOL    = 15;
const s32 SMALL_SPIDER_LIMIT   = 16;

const u64 PAUSE_OBJECTS  = 0x400;
const u64 OBJECT_ACTIVE  = 0x1;
const u64 OBJECT_VISIBLE = 0x10000;
const u32 STEP_HEIGHT    = 0x8;
const u32 VERTICAL_ONLY  = 0x100;
const u32 DEFEATED       = 0x80000;
const u32 PAUSE_MOVEMENT = 0x2000000;

inline bool IsCurrentStage(const char* name)
{
	const s32 stage = lbl_8025C400.mStage;
	return stage == FindStageIndexByName(name);
}

inline bool IsPlayerInSpydorMusicArea(const CGame& game)
{
	const f32 maxHeightDifference = 20.0f;
	const f32 margin              = 1.5f;
	const Vec playerPos           = game.mPlayer->mMoveTranslate;
	const XObjPool& pool          = game.mPools[SMALL_SPIDER_POOL];
	for (s32 i = 0; i < SMALL_SPIDER_LIMIT; ++i) {
		const XObjSpiderSmall* spider = reinterpret_cast<const XObjSpiderSmall*>(pool.mObjects + i * pool.mStride);
		if (!(spider->mStatus.mFlags & OBJECT_ACTIVE) || spider->mSpiderStatus.Check(DEFEATED) || !(spider->mStatus.mFlags & OBJECT_VISIBLE)
		    || spider->mSpiderStatus.Check(PAUSE_MOVEMENT)) {
			continue;
		}
		if (playerPos.y < HSD_JObjGetTranslationY(spider->mJObj) - maxHeightDifference
		    || playerPos.y > maxHeightDifference + HSD_JObjGetTranslationY(spider->mJObj)) {
			continue;
		}
		if (playerPos.x < margin + spider->mAreaPos.x || playerPos.x > spider->mAreaPos.x + spider->mAreaWidth - margin
		    || playerPos.z < margin + spider->mAreaPos.z || playerPos.z > spider->mAreaPos.z + spider->mAreaDepth - margin) {
			continue;
		}
		return true;
	}
	return false;
}

inline void UpdateMusic(XObjSpiderSmall* spider, CGame& game)
{
	CSound* sound = reinterpret_cast<CSound*>(&game.mSound);
	switch (spider->mMusicState) {
	case MUSIC_IDLE:
		if (IsPlayerInSpydorMusicArea(game) && game._5D080 == NULL) {
			const s32 track = game.mSound._2C4 > 0 ? 0 : game.mSound._2B4;
			if (track != SPYDOR_TRACK) {
				spider->mPreviousTrack       = track;
				spider->mPreviousTrackVolume = game.mSound._2CC;
				fn_8001E904(sound, SPYDOR_TRACK, 255);
				++spider->mMusicState;
			}
		}
		break;

	case MUSIC_PLAYING:
		if (fn_800665E0(reinterpret_cast<InfoScrn*>(game.mInfoScrn))) {
			const s16 itemCount = fn_80034E4C(SPYDOR_MUSIC_ITEM_ID);
			if (fn_8001E6C8(sound, SPYDOR_TRACK))
				fn_8001E660(sound, SPYDOR_TRACK);
			spider->mMusicState = itemCount > 0 ? MUSIC_WAITING_FOR_AREA_EXIT : MUSIC_IDLE;
			break;
		}
		// Fall through to the shared area-exit handling.
	case MUSIC_WAITING_FOR_AREA_EXIT:
		if (!IsPlayerInSpydorMusicArea(game) || game._5D080 != NULL) {
			if (spider->mPreviousTrack != 0) {
				fn_8001E904(sound, spider->mPreviousTrack, spider->mPreviousTrackVolume);
				spider->mMusicState = MUSIC_IDLE;
			} else if ((game.mSound._2C4 > 0 ? 0 : game.mSound._2B4) == SPYDOR_TRACK) {
				fn_8001E660(sound, SPYDOR_TRACK);
				spider->mMusicState = MUSIC_IDLE;
			}
		}
		break;
	}
}
} // namespace

/**
 * @note Address: 0x800FE17C
 * @note Size: 0xA38
 */
extern "C" void fn_800FE17C(XObjSpiderSmall* spider, u32 frames)
{
	CGame& game                      = lbl_8025C400;
	const bool stagePlaysSpydorMusic = !IsCurrentStage("stage00") && !IsCurrentStage("stage19");
	if (spider->_258 == 0 && stagePlaysSpydorMusic && !IsCurrentStage("stage07"))
		UpdateMusic(spider, game);

	if (game.mStatus.mFlags & PAUSE_OBJECTS)
		return;
	if (spider->_258 == 0)
		fn_800EA780(&lbl_8065B2C8, frames);
	if (!(spider->mStatus.mFlags & OBJECT_VISIBLE) && spider->mState != XObjSpiderSmall::STATE_DEFEAT)
		return;

	spider->vf148();
	fn_800FD5E0(spider, frames);
	if (!spider->mSpiderStatus.Check(PAUSE_MOVEMENT)) {
		(spider->*lbl_8022B230.mHandlers[spider->mState])(frames);
		CVec step;
		if (spider->mSpiderStatus.Check(VERTICAL_ONLY)) {
			step.Set(0.0f, spider->mSpeed, 0.0f);
		} else {
			if (spider->mSpiderStatus.Check(STEP_HEIGHT))
				spider->mMoveTranslate.y += spider->mHeightStep;
			else
				spider->mMoveTranslate.y = spider->mHome.y;
			step.x = spider->mSpeed * (f32)sin(spider->mHeading);
			step.y = 0.0f;
			step.z = spider->mSpeed * (f32)cos(spider->mHeading);
		}
		spider->SetRotateY(spider->mHeading, spider->mTurnSpeed);
		const CVec next = spider->mMoveTranslate + step * (f32)frames;
		spider->mMoveTranslate.Set(next);
		spider->mMoveTranslate.SetTarget(next);
		spider->SetPos(spider->mMoveTranslate, 0);
	}
	fn_80090ED4(spider, frames);
	fn_800F4F48(&spider->mFx, spider->mFxIndex, frames, 0);
}
