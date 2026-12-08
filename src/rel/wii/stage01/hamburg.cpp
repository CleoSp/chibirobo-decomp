#include "game/wii/cgame.h"
#include "game/wii/ceffect.h"
#include "game/wii/xact.h"
#include "rel/wii/stage01/hamburg.h"
#include "game/wii/placement.h"
#include "game/wii/xobjchr.h"

static f32 yakiRates[6];

// NONMATCHING: this build loads all twenty bytes up front; retail loads each level's bytes after the store before, in the
// order 3, 1, 2, 0, and adds the two low bytes and the two high bytes before it adds the sums.
extern "C" void SetYakiRates(const u8* data)
{
	s32 i;
	for (i = 0; i < 5; i++) {
		// a little-endian s32 per doneness level, /100; slot 0 keeps the reset 1.0
		const u32 rate = data[0] + (static_cast<u32>(data[1]) << 8) + (static_cast<u32>(data[2]) << 16) + (static_cast<u32>(data[3]) << 24);
		yakiRates[i + 1] = static_cast<s32>(rate) / 100.0f;
		data += 4;
	}
}

extern "C" void HamObj_Init(HamObj* slot, s32 id)
{
	slot->mId    = id;
	slot->mActor = gGame.mXObjs.mObjects[id];
	slot->mSide  = 0;
	slot->mDish  = NULL;
	slot->mAbove = NULL;
	switch (slot->mActor->mCoord.mPlacement->mObjectId) {
	case 0x1F9:
		slot->mYakiTime[1] = 0;
		slot->mYakiTime[0] = 0;
		slot->mType        = 1;
		break;
	case 0x263:
		slot->mYakiTime[1] = 9999;
		slot->mYakiTime[0] = 9999;
		slot->mType        = 2;
		break;
	case 0x264:
		slot->mYakiTime[1] = 9999;
		slot->mYakiTime[0] = 9999;
		slot->mType        = 3;
		break;
	default:
		slot->mType = 0;
		break;
	}
	if (slot->mActor != NULL) {
		slot->mActor->mStatus.mFlags |= 0x100000000ULL;
		slot->mActor->mStatus.mFlags |= 0x10000000000ULL;
	}
}

extern "C" void HamObj_StartFlip(HamObj* slot, u32 frames)
{
	slot->mFlipFrames = frames;
	CVec* actorPos    = slot->mActor->GetPos();
	CVec* playerPos   = gGame.GetPlayer()->GetPos();
	slot->mMoveAngle  = atan2(actorPos->x - playerPos->x, actorPos->z - playerPos->z);
	slot->SetState(&HamObj::StateFlip);
}

extern "C" void HamObj_StartSlide(HamObj* slot, f32 distance, f32 speed, f32 angle)
{
	slot->StartSlide(distance, speed, angle);
}

static u8 putDownActive;
static u8 yakiSoundPlayed;

extern "C" void HamObj_SetRot(HamObj* slot, f32 rot)
{
	slot->SetRot(rot);
}

f32 HamObj::GetStackHeight()
{
	return PlacementPosition(mActor->mCoord).y + 2.0f * mStackLevel;
}

// NONMATCHING: the recursion is unrolled differently and the stack slots differ.
extern "C" void HamObj_LowerStack(HamObj* slot)
{
	if (slot->mStackLevel > 0) {
		slot->mStackLevel--;
		Vec pos = *slot->mActor->GetPos();
		pos.y   = slot->GetStackHeight();
		slot->mActor->SetMoveDir(&pos, 0.1f);
		if (slot->mAbove != NULL) {
			HamObj_LowerStack(slot->mAbove);
		}
	}
}

static inline bool IsSamePos(const Vec& a, const Vec& b)
{
	return a.x == b.x && a.y == b.y && a.z == b.z;
}

static inline bool IsOnGasPlate(HamObj* slot)
{
	f32 x = slot->mActor->GetPos()->x;
	f32 z = slot->mActor->GetPos()->z;
	if (x < -289.0f || -239.0f < x || z < 21.4f || 62.6f < z) {
		return false;
	}
	return true;
}

static inline bool IsLeavingGasPlate(HamObj* slot)
{
	f32 x = slot->mActor->GetPos()->x;
	f32 z = slot->mActor->GetPos()->z;
	if ((62.6f < z && 0.0f < (f32)cos(slot->mMoveAngle)) || (z < 21.4f && (f32)cos(slot->mMoveAngle) < 0.0f)
	    || (-239.0f < x && 0.0f < (f32)sin(slot->mMoveAngle)) || (x < -289.0f && (f32)sin(slot->mMoveAngle) < 0.0f)) {
		return true;
	}
	return false;
}

static inline f32 AngleFrom(const Vec* from, const Vec* to)
{
	return atan2(to->x - from->x, to->z - from->z);
}

extern "C" HamObj* FindStackBase(Vec pos, s32 level, s32 id, f32 maxDist);

static inline bool HamObj_CheckSlideHit(HamObj* slot)
{
	HamObj* best = FindStackBase(*slot->mActor->GetPos(), slot->mStackLevel, slot->mId, 10.0f);
	if (best != NULL) {
		f32 angle = AngleFrom(slot->mActor->GetPos(), best->mActor->GetPos());
		f32 c     = cos(angle - slot->mMoveAngle);
		if ((f32)cos(45.0) < c) {
			f32 distance;
			angle    = AngleFrom(slot->mActor->GetPos(), best->mActor->GetPos());
			distance = slot->mSlideDistance * 0.5f;
			if (10.0f < distance) {
				distance = 10.0f;
			}
			best->StartSlide(distance, slot->mMoveSpeed, angle);
			if (IsOnGasPlate(slot)) {
				return true;
			}
		}
	}
	if (IsLeavingGasPlate(slot)) {
		return true;
	}
	return false;
}

// NONMATCHING: the recursion inside the inlined slide-hit test and the stack frame differ.
void HamObj::StateSlide()
{
	Vec pos;
	switch (mStateTime) {
	case 0:
		pos = *mActor->GetPos();
		pos.x += mSlideDistance * (f32)sin(mMoveAngle);
		pos.y = PlacementPosition(mActor->mCoord).y;
		pos.z += mSlideDistance * (f32)cos(mMoveAngle);
		mActor->SetMoveDir(&pos, mMoveSpeed);
		if (HamObj_CheckSlideHit(this)) {
			mActor->SetMoveDir(mActor->GetPos(), 0.0f);
			SetState(NULL);
		}
		if (mStateTime == 0) {
			mStateTime++;
		}
		break;
	case 1:
		if (HamObj_CheckSlideHit(this)) {
			mActor->SetMoveDir(mActor->GetPos(), 0.0f);
			SetState(NULL);
		} else if (IsSamePos(*mActor->GetPos(), mActor->mMoveTarget0)) {
			SetState(NULL);
		}
		if (mAbove != NULL && 8.0f < PSVECDistance(mActor->GetPos(), mAbove->mActor->GetPos())) {
			HamObj_LowerStack(mAbove);
			mAbove = NULL;
		}
		break;
	}
}

void HamObj::StateFlip()
{
	switch (mStateTime) {
	case 0:
		if (0.0f < (f32)cos(mActor->GetRotZ())) {
			mRotZ = 3.1415927f;
		} else {
			mRotZ = 0.0f;
		}
		mStateTime++;
		break;
	case 1:
		mFlipFrames -= 1.0f;
		if (0.0f < mFlipFrames) {
			f32 rot = mActor->GetRotZ();
			mActor->SetRotationZ(rot + (mRotZ - rot) / mFlipFrames);
		} else {
			PlayYakiSound();
			s32 level = mYakiTime[mSide] / 600;
			if (level >= 5) {
				level = 4;
			}
			mActor->SetAnim(level, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
			mSide = 1 - mSide;
			SetState(NULL);
		}
		break;
	case 2:
		break;
	}
}

// NONMATCHING: the slide angle and distance swap f30 and f31.
extern "C" void HamObj_Respawn(HamObj* slot)
{
	if (putDownActive) {
		slot->mActor->mStatus.mFlags &= ~0x100000000ULL;
	}
	if (slot->mType == 1) {
		slot->mSide        = 0;
		slot->mYakiTime[1] = 0;
		slot->mYakiTime[0] = 0;
		PlayYakiSound();
	} else {
		PlayWiiSoundEffect(&gGame.mSound, 0x296, 1.0f, 0.0f);
	}
	slot->mActor->SetPos(-231.8f, 77.5f, 50.0f);
	slot->mActor->SetAnim(0, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	slot->SetRot(0.0f);
	f32 angle    = 0.017453292f * (rand() % 60 + 240);
	f32 distance = 30.0f + rand() % 15;
	slot->StartSlide(distance, 0.5f, angle);
	slot->mSpawned    = 1;
	slot->mStackLevel = 0;
	slot->mAbove      = NULL;
}

extern "C" void PlayYakiSound(void)
{
	PlayWiiSoundEffect(&gGame.mSound, 0x293, 1.0f, 0.0f);
	yakiSoundPlayed = 1;
}

// NONMATCHING: retail folds the table address into the first store (stfsu); this build adds it separately.
extern "C" void ResetYakiRates(void)
{
	for (s32 i = 0; i < 6; i++) {
		yakiRates[i] = 1.0f;
	}
}

static HamObj hamObjs[9];
static HamDish hamDishes[4];
static XObj* tempActors[4];

static inline bool IsActive(XObj* actor)
{
	if (actor == NULL) {
		return false;
	}
	if (!(actor->mStatus.mFlags & 0x10000)) {
		return false;
	}
	return true;
}

static inline bool IsHeld(XObj* actor)
{
	XObjChr* player = gGame.GetPlayer();
	return player->mLift.mState != 0 && player->mLift.mTarget == actor;
}

static XObj* gasPlate;
static u8 playerOffGasPlate;
static u32 yakiLoopLevel;
static CStatus32 yakiResultFlags;

// NONMATCHING: the local vectors' stack slots and the register layout differ.
extern "C" void HamObj_Update(HamObj* slot, u32 step)
{
	if (!IsActive(slot->mActor)) {
		slot->mSpawned = 0;
	}

	if (slot->mType == 1 && slot->mSpawned && slot->mStackLevel == 0 && !IsHeld(slot->mActor)) {
		s32 oldLevel = slot->mYakiTime[slot->mSide] / 600 + 1;
		f32 rate;
		if (oldLevel < 1 || oldLevel >= ARRAY_SIZE(yakiRates)) {
			rate = 1.0f;
		} else {
			rate = yakiRates[oldLevel];
		}
		slot->mYakiTime[slot->mSide] += step * rate;

		s32 level = slot->mYakiTime[slot->mSide] / 600 + 1;
		if (oldLevel > 5) {
			oldLevel = 5;
		}
		if (level > 5) {
			level = 5;
		}

		CVec* actorPos = slot->mActor->GetPos();
		Vec scale;
		Vec pos;
		pos.x = actorPos->x;
		pos.y = actorPos->y;
		pos.z = actorPos->z;
		pos.y += 2.5f;
		scale.x = scale.y = scale.z = 1.0f;

		if (level < 4 && oldLevel < level) {
			Vec rot                = { 0.0f, 0.0f, 0.0f };
			EffectInstance* effect = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x3A, 0);
			if (effect != NULL) {
				effect->pos   = pos;
				effect->rot   = rot;
				effect->scale = scale;
				UpdateEffectMtx(effect);
			}
		}
		if (level == 4) {
			if (slot->mYakiTime[slot->mSide] % 180 == 0) {
				fn_800A12F8(gGame.mEvtPtcl.mEffects, 0x3B, FALSE);
				Vec rot                = { 0.0f, 0.0f, 0.0f };
				EffectInstance* effect = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x3B, 0);
				if (effect != NULL) {
					effect->pos   = pos;
					effect->rot   = rot;
					effect->scale = scale;
					UpdateEffectMtx(effect);
				}
			}
		} else if (level >= 5) {
			if (slot->mYakiTime[slot->mSide] % 120 == 0) {
				fn_800A12F8(gGame.mEvtPtcl.mEffects, 0x3B, FALSE);
				Vec rot                = { 0.0f, 0.0f, 0.0f };
				EffectInstance* effect = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x3B, 0);
				if (effect != NULL) {
					effect->pos   = pos;
					effect->rot   = rot;
					effect->scale = scale;
					UpdateEffectMtx(effect);
				}
			}
		}

		if (yakiLoopLevel < 1) {
			yakiLoopLevel = 1;
		}
		if (level >= 4) {
			yakiLoopLevel = 2;
		}

		if (slot->mYakiEffect == NULL) {
			MtxP mtx               = slot->mActor->GetWorldMtx(1);
			EffectInstance* effect = fn_800A11A4(gGame.mEvtPtcl.mEffects, 0x78, 0);
			if (effect != NULL) {
				effect->mtx = mtx;
				UpdateEffectMtx(effect);
			}
			slot->mYakiEffect = effect;
		}
	}

	if (slot->mState != NULL) {
		(slot->*(slot->mState))();
	} else if (slot->mSpawned && slot->mDish == NULL) {
		Vec center;
		center.x  = -263.9f;
		center.y  = 76.98f;
		center.z  = 42.0f;
		f32 angle = AngleFrom(slot->mActor->GetPos(), &center);
		if (!IsOnGasPlate(slot)) {
			slot->StartSlide(5.0f, 0.2f, angle);
			slot->mStackLevel = 0;
		} else if (slot->mStackLevel == 0 && playerOffGasPlate) {
			if (PSVECDistance(gGame.GetPlayer()->GetPos(), slot->mActor->GetPos()) < 8.0f) {
				slot->StartSlide(5.0f, 0.2f, angle);
			}
		} else if (slot->GetStackHeight() < slot->mActor->GetPos()->y) {
			slot->StartSlide(0.0f, 0.5f, angle);
		}

		if (!putDownActive && !(slot->mActor->mStatus.mFlags & 0x100000000ULL)
		    && (slot->mAbove == NULL || (slot->mAbove != NULL && slot->mStackLevel == slot->mAbove->mStackLevel))) {
			slot->mActor->mStatus.mFlags |= 0x100000000ULL;
		}
	}

	if (slot->mSpawned && slot->mActor->GetPos()->y < 77.5f) {
		slot->mActor->SetTranslateY(78.0f);
		slot->mActor->SetRotationZ(slot->mRotZ);
	}
}

extern "C" void UpdateHamObjs(u32 arg)
{
	if (gasPlate == NULL) {
		return;
	}
	f32 x = gGame.GetPlayer()->GetPos()->x;
	f32 z = gGame.GetPlayer()->GetPos()->z;
	if (x < -289.0f || -239.0f < x || z < 21.4f || 62.6f < z) {
		playerOffGasPlate = 1;
	} else {
		playerOffGasPlate = 0;
	}
	yakiLoopLevel = 0;
	for (u32 i = 0; i < 9; i++) {
		HamObj* slot = &hamObjs[i];
		if (IsActive(slot->mActor)) {
			HamObj_Update(slot, arg);
		}
	}
	switch (yakiLoopLevel) {
	case 1:
		StopWiiSfx(&gGame.mSound, 0x295, 0.0f);
		PlayWiiSoundEffect(&gGame.mSound, 0x294, 1.0f, 0.0f);
		SetWiiSfxVolume(&gGame.mSound, 0x294, 1.0f, 0.0f);
		break;
	case 2:
		StopWiiSfx(&gGame.mSound, 0x294, 0.0f);
		PlayWiiSoundEffect(&gGame.mSound, 0x295, 1.0f, 0.0f);
		SetWiiSfxVolume(&gGame.mSound, 0x295, 1.0f, 0.0f);
		break;
	default:
		if (gGame.mSound.GetTrackVolume(0x294) == 1.0f) {
			FadeOutGameSfx(&gGame.mSound, 0x294, 3.0f);
		}
		if (gGame.mSound.GetTrackVolume(0x295) == 1.0f) {
			FadeOutGameSfx(&gGame.mSound, 0x295, 3.0f);
		}
		break;
	}
}

static inline bool IsOnTopOf(HamObj* other, HamObj* slot)
{
	return other->mAbove != NULL ? other->mAbove->mId == slot->mId : false;
}

// NONMATCHING: the game, array and object registers differ.
extern "C" void HamObj_StartPutDown(HamObj* slot)
{
	XObjChr* player = gGame.GetPlayer();
	if (IsHeld(slot->mActor)) {
		putDownActive = 1;
		for (s32 i = 0; i < 9; i++) {
			HamObj* other = &hamObjs[i];
			if (IsActive(other->mActor)) {
				other->mActor->mStatus.mFlags &= ~0x100000000ULL;
				if (IsOnTopOf(other, slot)) {
					other->mAbove = NULL;
				}
			}
		}
		slot->SetState(&HamObj::StatePutDown);
	} else if (player->mLift.mState == 4) {
		player->mLift.mState = 6;
	}
}

// NONMATCHING: the dish reset and the gas plate scan use different registers.
extern "C" void InitHamburg(void)
{
	s32 i;
	for (i = 0; i < ARRAY_SIZE(hamObjs); i++) {
		hamObjs[i].mId         = -1;
		hamObjs[i].mActor      = NULL;
		hamObjs[i].mState      = NULL;
		hamObjs[i].mYakiEffect = NULL;
	}

	for (i = 0; i < ARRAY_SIZE(hamDishes); i++) {
		hamDishes[i].mId    = -1;
		hamDishes[i].mActor = NULL;
	}

	s32 count = gGame.mXObjs.mObjectCount;
	gasPlate  = NULL;
	for (i = 0; gasPlate == NULL && i < count; i++) {
		XObj* actor = gGame.mXObjs.mObjects[i];
		if ((actor->mStatus.mFlags & 1) && actor->mCoord.mPlacement->mObjectId == 0x200) {
			gasPlate = actor;
		}
	}
	if (gasPlate != NULL) {
		gasPlate->mStatus.mFlags &= ~0x200000000ULL;
	}

	for (i = 0; i < ARRAY_SIZE(tempActors); i++) {
		tempActors[i] = NULL;
	}
	yakiResultFlags.mFlags = 0;
	putDownActive          = 0;
	SuppressIdleHudCounters(&gGame.mInfoScrn);
}

// NONMATCHING: retail tests the effect pointer twice; the slot, group and effect cursors use different callee-saved registers.
extern "C" void ExitHamburg(void)
{
	if (gasPlate != NULL) {
		gasPlate->mStatus.mFlags |= 0x200000000ULL;
	}

	for (u32 i = 0; i < 9; i++) {
		HamObj* slot = &hamObjs[i];
		if (slot->mYakiEffect != NULL) {
			RetireEffect(&slot->mYakiEffect->handle, FALSE);
		}
		slot->mId         = -1;
		slot->mActor      = NULL;
		slot->mState      = NULL;
		slot->mYakiEffect = NULL;
	}
	gasPlate = NULL;

	for (u32 group = 0; group < 6; group++) {
		for (s32 i = 0; i < 0x80; i++) {
			if (!gGame.mEvtPtcl.mEffects[i].IsFinished() && gGame.mEvtPtcl.mEffects[i].group == group) {
				RetireEffect(&gGame.mEvtPtcl.mEffects[i].handle, TRUE);
			}
		}
	}
	StopWiiSfx(&gGame.mSound, 0x294, 0.0f);
	StopWiiSfx(&gGame.mSound, 0x295, 0.0f);
	AllowIdleHudCounters(&gGame.mInfoScrn);
}

extern "C" HamObj* FindHamObjByActor(XObj* actor)
{
	if (actor == NULL) {
		return NULL;
	}
	for (s32 i = 0; i < 9; i++) {
		XObj* current = hamObjs[i].mActor;
		if (current != NULL && current->mPoolIndex == actor->mPoolIndex) {
			return &hamObjs[i];
		}
	}
	return NULL;
}

// NONMATCHING: the registers differ.
extern "C" HamObj* FindHamObj(s32 id)
{
	if (id < 0) {
		return FindHamObjByActor(gGame.GetPlayer()->mLift.mTarget);
	}
	for (s32 i = 0; i < 9; i++) {
		if (hamObjs[i].mActor != NULL && hamObjs[i].mId == id) {
			return &hamObjs[i];
		}
	}
	return NULL;
}

extern "C" HamObj* RegisterHamObj(s32 id)
{
	HamObj* slot = FindHamObj(id);
	if (slot != NULL) {
		return slot;
	}

	for (s32 i = 0; i < 9; i++) {
		if (hamObjs[i].mActor == NULL) {
			slot = &hamObjs[i];
			HamObj_Init(slot, id);
			return slot;
		}
	}
	return NULL;
}

// NONMATCHING: the callee-saved registers and the loop comparison differ.
extern "C" HamObj* FindFacingHamburg(void)
{
	HamObj* best = NULL;
	f32 bestDist = 0.0f;

	for (u32 i = 0; i < 9; i++) {
		HamObj* slot = &hamObjs[i];
		if (IsActive(slot->mActor) && (slot->mActor->mStatus.mFlags & 0x100000000ULL) && slot->mStackLevel <= 0
		    && slot->mActor->mCoord.mPlacement->mObjectId == 0x1F9) {
			CVec* actorPos = slot->mActor->GetPos();
			f32 dist       = PSVECDistance(gGame.GetPlayer()->GetPos(), actorPos);
			f32 angle      = AngleFrom(gGame.GetPlayer()->GetPos(), slot->mActor->GetPos());
			f32 c          = cos(angle - gGame.GetPlayer()->mMoveRotate.y);
			if ((f32)cos(0.7853981852531433) < c && dist < 15.0f && (best == NULL || dist < bestDist)) {
				best     = slot;
				bestDist = dist;
			}
		}
	}
	return best;
}

extern "C" HamObj* FindFreeHamObj(void)
{
	for (s32 i = 0; i < 9; i++) {
		if (!IsActive(hamObjs[i].mActor)) {
			return &hamObjs[i];
		}
	}
	return NULL;
}

extern "C" HamDish* FindHamDish(s32 id)
{
	for (s32 i = 0; i < 4; i++) {
		if (hamDishes[i].mActor != NULL && hamDishes[i].mId == id) {
			return &hamDishes[i];
		}
	}
	return NULL;
}

static inline void AddToHamDish(HamDish* group, HamObj* slot)
{
	for (s32 i = 0; i < 4; i++) {
		if (group->mObjs[i] == NULL) {
			group->mObjs[i] = slot;
			break;
		}
	}
}

// NONMATCHING: the registers differ.
extern "C" s32 PutHeldHamObjOnDish(s32 id)
{
	XObjChr* player = gGame.GetPlayer();
	if (IsLiftTargetPlug(&player->mLift)) {
		return -1;
	}

	HamObj* slot = FindHamObjByActor(player->mLift.mTarget);
	if (slot == NULL) {
		return -1;
	}

	HamDish* group = FindHamDish(id);
	slot->mDish    = group;
	AddToHamDish(group, slot);
	if (player->mLift.mState == 4) {
		player->mLift.mState = 6;
	}
	return slot->mId;
}

// NONMATCHING: retail branches to SetYakiRates; this build inlines it.
extern "C" void fn_80170EE4(const u8* data)
{
	SetYakiRates(data);
}

extern "C" s32 CountHamDishObjs(HamDish* group)
{
	for (s32 i = 0; i < 4; i++) {
		if (group->mObjs[i] == NULL) {
			return i;
		}
	}
	return 4;
}

// NONMATCHING: the game, dish, index and zero registers differ.
extern "C" HamDish* RegisterHamDish(s32 id)
{
	HamDish* group = FindHamDish(id);
	if (group != NULL) {
		return group;
	}

	for (s32 i = 0; i < 4; i++) {
		if (hamDishes[i].mActor == NULL) {
			group           = &hamDishes[i];
			group->mId      = id;
			group->mActor   = gGame.mXObjs.mObjects[id];
			group->mObjs[0] = NULL;
			group->mObjs[1] = NULL;
			group->mObjs[2] = NULL;
			group->mObjs[3] = NULL;
			return group;
		}
	}
	return NULL;
}

extern "C" void ClearTempActors(void)
{
	for (s32 i = 0; i < 4; i++) {
		if (tempActors[i] != NULL) {
			tempActors[i]->mStatus.mFlags &= ~0x10000ULL;
			tempActors[i] = NULL;
		}
	}
}

// NONMATCHING: the callee-saved registers differ by one.
extern "C" void UpdateHamPickupFlags(void)
{
	putDownActive = 0;
	for (u32 i = 0; i < 9; i++) {
		HamObj* slot = &hamObjs[i];
		if (!IsActive(slot->mActor)) {
			continue;
		}
		if (slot->mDish != NULL) {
			slot->mActor->mStatus.mFlags &= ~0x100000000ULL;
			slot->mActor->mStatus.mFlags &= ~0x10000000000ULL;
		} else {
			HamObj* best = FindStackBase(*slot->mActor->GetPos(), slot->mStackLevel + 1, slot->mId, 7.0f);
			if (best == NULL) {
				slot->mActor->mStatus.mFlags |= 0x100000000ULL;
			}
		}
	}
	ClearTempActors();
}

extern "C" HamObj* FindStackBase(Vec pos, s32 level, s32 id, f32 maxDist)
{
	HamObj* best = NULL;

	for (u32 i = 0; i < 9; i++) {
		HamObj* other = &hamObjs[i];
		if (IsActive(other->mActor) && id != other->mId && level == other->mStackLevel && other->mDish == NULL && !IsHeld(other->mActor)) {
			pos.y    = other->mActor->GetPos()->y;
			f32 dist = PSVECDistance(other->mActor->GetPos(), &pos);
			if (dist < maxDist) {
				best    = other;
				maxDist = dist;
			}
		}
	}
	return best;
}

extern "C" void AddTempActor(s32 id)
{
	for (s32 i = 0; i < 4; i++) {
		if (tempActors[i] == NULL) {
			XObj* actor;
			if (gGame.mEvt.mData.mScript != NULL) {
				actor = ResolveEventObjectId(&gGame.mEvt.mData, id);
			} else {
				actor = NULL;
			}
			tempActors[i] = actor;
			tempActors[i]->mStatus.mFlags |= 0x10000ULL;
			return;
		}
	}
}

extern "C" s32 CheckYakiResult(void)
{
	if (gGame.mEvt.mData.mScript != NULL) {
		return 0;
	}

	XObj* player = gGame.GetPlayer();
	if (player->GetPos()->x < -295.0f || -225.0 < player->GetPos()->x || player->GetPos()->z < 10.0f || 74.0f < player->GetPos()->z) {
		return 9;
	}

	s32 result = 0;
	if (result == 0 && !(yakiResultFlags.mFlags & 2)) {
		for (u32 i = 0; i < 9 && result == 0; i++) {
			HamObj* slot = &hamObjs[i];
			if (IsActive(slot->mActor) && slot->mActor->mCoord.mPlacement->mObjectId == 0x1F9 && slot->mYakiTime[0] / 600 + 1 >= 3
			    && slot->mYakiTime[1] / 600 + 1 >= 3) {
				result = 1;
			}
		}
		if (result != 0) {
			yakiResultFlags.mFlags |= 2;
		}
	}

	if (result == 0 && !(yakiResultFlags.mFlags & 4)) {
		for (u32 i = 0; i < 9 && result == 0; i++) {
			HamObj* slot = &hamObjs[i];
			if (IsActive(slot->mActor) && slot->mActor->mCoord.mPlacement->mObjectId == 0x1F9
			    && (slot->mYakiTime[0] / 600 + 1 >= 5 || slot->mYakiTime[1] / 600 + 1 >= 5)) {
				result = 2;
			}
		}
		if (result != 0) {
			yakiResultFlags.mFlags |= 4;
		}
	}
	return result;
}

// NONMATCHING: the switch's block layout and the local registers differ.
void HamObj::StatePutDown()
{
	XObjChr* player = gGame.GetPlayer();

	switch (mStateTime) {
	case 0: {
		if (player->mLift.mState != 6 || player->GetAnimId() != 9) {
			break;
		}
		if (player->GetAnimFrame() < 15.0f) {
			break;
		}

		if (IsHeld(mActor)) {
			player->mLift.mTarget = NULL;
		}
		mActor->mStatus.mFlags &= ~0x400000000000000ULL;
		mMoveAngle = player->mMoveRotate.y;
		mMoveSpeed = 2.0f;
		Vec pos    = *mActor->GetPos();
		pos.x += 5.0f * (f32)sin(mMoveAngle);
		pos.z += 5.0f * (f32)cos(mMoveAngle);

		if (mDish != NULL) {
			PlayWiiSoundEffect(&gGame.mSound, 0x296, 1.0f, 0.0f);
			pos         = *mDish->mActor->GetPos();
			mStackLevel = CountHamDishObjs(mDish);
			pos.y       = GetStackHeight();
			mActor->SetMoveDir(&pos, mMoveSpeed);
			SetState(NULL);
			if (mYakiEffect != NULL) {
				RetireEffect(&mYakiEffect->handle, FALSE);
			}
			mYakiEffect = NULL;
			UpdateHamPickupFlags();
			break;
		}

		if (mType == 1) {
			PlayYakiSound();
		}

		for (s32 level = 4; level >= 0; level--) {
			HamObj* base = FindStackBase(pos, level, mId, 5.0f);
			if (base != NULL) {
				base->mAbove = this;
				mStackLevel  = base->mStackLevel + 1;
				pos.y        = GetStackHeight();
				mActor->SetMoveDir(&pos, mMoveSpeed);
				SetState(&HamObj::StateStackLand);
				UpdateHamPickupFlags();
				return;
			}
		}

		UpdateHamPickupFlags();
		mStackLevel = 0;
		pos.y       = GetStackHeight();
		mActor->SetMoveDir(&pos, mMoveSpeed);
		mStateTime++;
		break;
	}
	case 1:
		if (PSVECDistance(mActor->GetPos(), &mActor->mMoveTarget0) <= 0.001f) {
			UpdateHamPickupFlags();
			if (IsOnGasPlate(this)) {
				Vec pos = *mActor->GetPos();
				pos.y   = PlacementPosition(mActor->mCoord).y;
				mActor->SetMoveDir(&pos, 10.0f);
				StartSlide(5.0f, 0.2f, mMoveAngle);
			} else {
				mStackLevel = 1;
				SetState(NULL);
			}
		}
		break;
	}
}

// NONMATCHING: the registers around the inlined slide-hit test differ.
void HamObj::StateStackLand()
{
	f32 dist = PSVECDistance(mActor->GetPos(), &mActor->mMoveTarget0);
	if (HamObj_CheckSlideHit(this)) {
		mActor->SetMoveDir(mActor->GetPos(), 0.0f);
		SetState(NULL);
	} else if (dist <= 0.001f) {
		SetState(NULL);
	}
}
