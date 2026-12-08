#include "game/wii/cgame.h"
#include "game/wii/fighter.h"
#include "game/wii/xobj.h"
#include "game/wii/cgs.h"
#include "game/wii/ccameraaction.h"
#include "game/wii/globals.h"
#include "game/wii/xobjchr.h"
#include <math.h>
#include <stdlib.h>

extern s32 gScreenSafeLeft;
extern s32 gScreenSafeRight;
extern s32 gScreenSafeTop;
extern s32 gPointerScreenWidth;

namespace fighter {

class CCameraActionFighter : public CInterfaceCameraAction {
public:
	CCameraActionFighter()
	{
		mTargetMtx        = NULL;
		mInterestOffset.x = mInterestOffset.y = mInterestOffset.z = 0.0f;
		mEyeOffset.x = mEyeOffset.y = mEyeOffset.z = 0.0f;
		mCenterView                                = true;
	}
	virtual ~CCameraActionFighter() { }

	void SetEyeOffset(Vec eye)
	{
		mCenterView = false;
		mEyeOffset  = eye;
	}
	void SetInterestOffset(Vec interest) { mInterestOffset = interest; }
	void SetTargetMtx(MtxP mtx) { mTargetMtx = mtx; }

	virtual void Update(u32 step);
	virtual void Init();
	virtual u32 GetMode() { return 0; }
	virtual u32 GetCameraFlags() { return 11; }
	virtual f32 GetFollowDivisor() { return 0.1f; }

	MtxP mTargetMtx;
	Vec mInterestOffset;
	Vec mEyeOffset;
	u8 _5C[0xC];
	bool mCenterView;
};

// NONMATCHING: retail stores false or true for the toggle in two branches
void CCameraActionFighter::Update(u32 step)
{
	Vec v;

	if (mTargetMtx == NULL) {
		return;
	}
	CPad pad(0);
	if (pad.mPad->mTrigger & 0x800ULL) { // C on the Nunchuk toggles the centred and chase views
		mCenterView = !mCenterView;
	}
	SetFov(40.0f);
	if (mCenterView) {
		v.x = v.y = v.z = 0.0f;
		v.z             = 80.0f;
		PSMTXMultVec(mTargetMtx, &v, &v);
		SetInterest(v);
		v.x = v.z = 0.0f;
		SetEye(v);
	} else {
		PSMTXMultVec(mTargetMtx, &mEyeOffset, &v);
		SetEye(v);
		PSMTXMultVec(mTargetMtx, &mInterestOffset, &v);
		SetInterest(v);
	}
}

} // namespace fighter

struct MatoList;

struct Mato {
	Mato()
	{
		mObj         = NULL;
		mId          = -1;
		mMarkerColor = 0xFFFFFFC8;
	}

	void Set(XObj* obj, MatoList* list, s32 id);
	void Update();
	CVec GetPos();

	s32 mId;
	XObj* mObj;
	f32 mScreenX;
	f32 mScreenY;
	f32 mScreenZ;
	u32 mMarkerColor;
	u8 mOnScreen;
	u8 mPending;
	u8 _1A[2];
	s32 mOnScreenTime;
	f32 mMarkerPhase;
	s32 mShotsLeft;
	s32 mHitsLeft;
	s32 mKind;
	MatoList* mList;
};
STATIC_ASSERT(sizeof(Mato) == 0x34);

struct MatoList {
	s32 mCount;
	Vec mAimPos;
	s32 mScore;
	s32 mFrameCount;
	f32 mProgress;
	u32 mTimeLeft;
	s32 mKindPoints[2];
	Mato* mDestroyed;
	Mato mMatos[0x50];
};
STATIC_ASSERT(sizeof(MatoList) == 0x106C);

static CStatus32 shotEvents;
static f32 reticleSpin[10];
static fighter::CCameraActionFighter fighterCamera;
static MatoList matoList;

void Mato::Set(XObj* obj, MatoList* list, s32 id)
{
	mObj          = obj;
	mId           = id;
	mOnScreenTime = 0;
	mPending      = FALSE;
	mMarkerPhase  = rand() % 0x10000;
	mObj->mStatus.mFlags |= 0x10000ULL;
	switch (mObj->GetKind()) {
	case 0x14D:
		mShotsLeft = 1;
		mHitsLeft  = 1;
		mKind      = 0;
		break;
	case 0x2EA:
		mShotsLeft = 3;
		mHitsLeft  = 3;
		mKind      = 1;
		break;
	}
	mList = list;
}

CVec Mato::GetPos()
{
	return *mObj->GetPos();
}

// NONMATCHING: retail lays the object's flag test out with one more branch.
void Mato::Update()
{
	if (mObj != NULL && (mObj->mStatus.mFlags & 1) && !mPending) {
		f32 halfW = mObj->GetFloorXZExtent() / 2.0f;
		if (halfW < 1.0f) {
			halfW = 1.0f;
		}
		f32 height = mObj->GetCollisionHeight();
		if (height < 1.0f) {
			height = 1.0f;
		}
		f32 projW;
		f32 projH;
		if (mObj->ProjectVisibleBounds(&projW, &projH, NULL, halfW, height)) {
			mOnScreen = TRUE;
			if (projW > projH) {
				projW = projH;
			}
			Vec zero = { 0.0f, 0.0f, 0.0f };
			mObj->ProjectOffsetToScreen(&zero, &mScreenX, &mScreenY, &mScreenZ, NULL);
			mScreenY -= projW / 2.0f;
		} else {
			mOnScreen = FALSE;
		}
	}
}

void fighter::CCameraActionFighter::Init()
{
	mCenterView = false;
}

extern "C" void AddMato(XObj* obj, s32 id)
{
	if ((u32)matoList.mCount >= 0x50) {
		return;
	}
	Mato* item = &matoList.mMatos[matoList.mCount++];
	item->Set(obj, &matoList, id);
}

struct Shot {
	Shot() { }
	~Shot() { }

	void Start(Vec from, Vec to, Mato* item);
	void Update(u32 dt);
	void Draw();

	u8 mActive;
	u8 _01[3];
	Vec mStartPos;
	Vec mEndPos;
	Vec mPos;
	Vec mVelocity;
	s32 mTimer;
	Vec mTrail[10];
	Mato* mTarget;
	CStatus32 mResult;
};
STATIC_ASSERT(sizeof(Shot) == 0xBC);

struct ShotList {
	void Add(Vec from, Vec to, Mato* item)
	{
		u32 i;
		for (i = 0; i < 5; i++) {
			if (!mShots[i].mActive) {
				break;
			}
		}
		if (i < 5) {
			mShots[i].Start(from, to, item);
		}
	}

	Shot mShots[5];
	s32 mHitStreak;
	s32 mMissStreak;
};
STATIC_ASSERT(sizeof(ShotList) == 0x3B4);

void Shot::Update(u32 dt)
{
	if (mActive) {
		mTimer -= dt;
		if (mTimer <= 0) {
			mActive    = false;
			Mato* item = mTarget;
			if (item != NULL) {
				if (--item->mHitsLeft > 0) {
					item->mPending = false;
				} else if (item->mObj != NULL && (item->mObj->mStatus.mFlags & 0x10000ULL)) {
					item->mList->mDestroyed = item;
					item->mList->mScore += item->mList->mKindPoints[item->mKind];
					shotEvents.mFlags |= 1;
				}
				mResult.mFlags |= 1;
			} else {
				mResult.mFlags |= 2;
			}
		} else {
			mPos.x = mVelocity.x * dt + mPos.x;
			mPos.y = mVelocity.y * dt + mPos.y;
			mPos.z = mVelocity.z * dt + mPos.z;
			for (s32 j = 9; j > 0; j--) {
				mTrail[j] = mTrail[j - 1];
			}
			mTrail[0] = mPos;
		}
	}
}

// a little endian word out of a loaded file, 0 without one
static inline u32 ReadOptionalResourceOffset(const u8* p)
{
	return p != NULL ? ReadResourceOffset(p) : 0;
}

struct FighterAim {
	FighterAim() { mTarget = NULL; }

	Vec mPos;
	f32 mScreenX;
	f32 mScreenY;
	f32 mScreenZ;
	Mato* mTarget;
};

struct Fighter {
	~Fighter() { }

	void SetParams(u8* data);

	XObj* mBody;
	XObj* mPath;
	XObj* mExtra;
	Mtx mBodyMtx;
	Mtx mPlayerMtx;
	Mtx mExtraMtx;
	f32 mPlayerRotY;
	f32 mFrame;
	f32 mPrevFrame;
	f32 mEndFrame;
	f32 mSpeed;
	u8* mSpeedRates;
	u8* mParams;
	u32 _B8;
	u32 mTimeLeft;
	u8 _C0[8];
	Vec mPos;
	u8 _D4[0xC];
	f32 mMinSpeed;
	f32 mMaxSpeed;
	f32 mAccel;
	f32 mFireSlowdown;
	s32 mTimeLimit;
	FighterAim mAim;
	Mato* mLastTarget;
	ShotList mShots;

	void SetTarget(Mato* target)
	{
		mAim.mTarget = target;
		if (target != NULL) {
			mLastTarget = target;
		}
	}
};
STATIC_ASSERT(sizeof(Fighter) == 0x4C8);

static Fighter fighterWork;
extern s32 fireHoldFrames;
extern u8 lbl_5_bss_0;

// NONMATCHING: the size arithmetic loads in another order and the trail loop schedules its alpha and arguments differently.
void Shot::Draw()
{
	if (!mActive) {
		return;
	}
	gGame.mGs.mBillboardEnabled = TRUE;
	f32 border                  = 3.0f;
	f32 smallSize               = 1.0f + border;
	f32 largeSize               = 2.0f + border;
	gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
	for (s32 j = 0; j < 10; j++) {
		u32 alpha = 96.0f * (1.0f - 0.1f * j);
		Vec up    = { 0.0f, 0.0f, 0.0f };
		DrawGsCircle(&gGame.mGs, 16, alpha | 0xFFFFFF00, 0xFFFFFF00, mTrail[j].x, mTrail[j].y, mTrail[j].z, smallSize, smallSize, up.x,
		             up.y, up.z);
	}
	gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)2, (GXBlendFactor)4, (GXLogicOp)15);
	{
		Vec up = { 0.0f, 0.0f, 0.0f };
		DrawGsCircle(&gGame.mGs, 16, 0xFFFFFF80, 0xFFFFFF00, mPos.x, mPos.y, mPos.z, smallSize, smallSize, up.x, up.y, up.z);
	}
	{
		Vec up = { 0.0f, 0.0f, 0.0f };
		DrawGsCircle(&gGame.mGs, 16, 0xFFFFFF80, 0xFFFFFF00, mPos.x, mPos.y, mPos.z, largeSize, largeSize, up.x, up.y, up.z);
	}
	gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
	{
		Vec up = { 0.0f, 0.0f, 0.0f };
		DrawGsCircle(&gGame.mGs, 16, 0x64FF64C8, 0x64FF6400, mPos.x, mPos.y, mPos.z, largeSize, largeSize, up.x, up.y, up.z);
	}
	gGame.mGs.mBillboardEnabled = FALSE;
}

void Shot::Start(Vec from, Vec to, Mato* item)
{
	mActive     = true;
	mStartPos   = from;
	mEndPos     = to;
	mPos        = from;
	mTarget     = item;
	mTimer      = 60;
	mVelocity.x = (mEndPos.x - mStartPos.x) / mTimer;
	mVelocity.y = (mEndPos.y - mStartPos.y) / mTimer;
	mVelocity.z = (mEndPos.z - mStartPos.z) / mTimer;
	for (s32 i = 0; i < ARRAY_SIZE(mTrail); i++) {
		mTrail[i] = mPos;
	}
	PlayWiiSoundEffect(&gGame.mSound, 0x78, 1.0f, 0.0f);
}

extern "C" void ShotList_Update(ShotList* list, u32 dt)
{
	for (u32 i = 0; i < 5; i++) {
		Shot* entry = &list->mShots[i];
		if (!entry->mActive) {
			continue;
		}
		entry->Update(dt);
		if (entry->mResult.mFlags & 1) {
			list->mHitStreak++;
			list->mMissStreak = 0;
			if (list->mHitStreak >= 5) {
				shotEvents.mFlags |= 4;
				list->mHitStreak = 0;
			}
		} else if (entry->mResult.mFlags & 2) {
			list->mHitStreak = 0;
			list->mMissStreak++;
			if (list->mMissStreak >= 5) {
				shotEvents.mFlags |= 8;
				list->mMissStreak = 0;
			}
		}
		entry->mResult.mFlags = 0;
	}
}

struct FighterPanels {
	s32 mLowerState;
	s32 mCenterState;
	f32 mLowerOpen;
	f32 mCenterOpen;
	s32 mLowerFrame;
	s32 mCenterFrame;
	s32 mLowerFrameTimer;
	s32 mCenterFrameTimer;
	s32 mCenterVariant;
};
STATIC_ASSERT(sizeof(FighterPanels) == 0x24);

struct PilotNwing {
	XObj* mCarriedObj;
	XObj* mPathObj;
	XObj* mAttachedObj0;
	XObj* mAttachedObj1;
	Mtx mCarriedMtx;
	Mtx mAttachedMtx0;
	Mtx mAttachedMtx1;
	f32 mAnimFrame;
	f32 _A4;
};
STATIC_ASSERT(sizeof(PilotNwing) == 0xA8);

static PilotNwing pilotNwing;
static FighterPanels panels;

extern "C" void FighterPanels_Update(FighterPanels* fade, u32 dt)
{
	switch (fade->mLowerState) {
	case 0:
		break;
	case 1:
		fade->mLowerOpen += 0.06f * dt;
		if (fade->mLowerOpen > 1.0f) {
			fade->mLowerOpen  = 1.0f;
			fade->mLowerState = 0;
		}
		break;
	case 2:
		fade->mLowerOpen -= 0.06f * dt;
		if (fade->mLowerOpen < 0.0f) {
			fade->mLowerOpen  = 0.0f;
			fade->mLowerState = 0;
		}
		break;
	}
	fade->mLowerFrameTimer -= dt;
	if (--fade->mLowerFrameTimer < 0) {
		fade->mLowerFrame++;
		if (fade->mLowerFrame > 8) {
			fade->mLowerFrame = 0;
		}
		fade->mLowerFrameTimer = 6;
	}
	switch (fade->mCenterState) {
	case 0:
		break;
	case 1:
		fade->mCenterOpen += 0.06f * dt;
		if (fade->mCenterOpen > 1.0f) {
			fade->mCenterOpen  = 1.0f;
			fade->mCenterState = 0;
		}
		break;
	case 2:
		fade->mCenterOpen -= 0.06f * dt;
		if (fade->mCenterOpen < 0.0f) {
			fade->mCenterOpen  = 0.0f;
			fade->mCenterState = 0;
		}
		break;
	}
	fade->mCenterFrameTimer -= dt;
	if (--fade->mCenterFrameTimer < 0) {
		fade->mCenterFrame++;
		if (fade->mCenterFrame >= (fade->mCenterVariant == 0 ? 6 : 7)) {
			fade->mCenterFrame = 0;
		}
		fade->mCenterFrameTimer = 6;
	}
}

extern u8* soundCueTable;

extern "C" void ClearFighterObjects(void)
{
	fighterWork.mBody = fighterWork.mPath = fighterWork.mExtra = NULL;
	pilotNwing.mCarriedObj = pilotNwing.mPathObj = NULL;
}

static inline void Fighter_Init(Fighter* work, XObj* body, XObj* path, XObj* extra)
{
	work->mBody  = body;
	work->mPath  = path;
	work->mExtra = extra;
	work->mBody->mStatus.mFlags |= 0x10000ULL;
	work->mBody->mStatus.mFlags |= 0x40000ULL;
	work->mPath->mStatus.mFlags &= ~0x10000ULL;
	work->mFrame       = 0.0f;
	work->mEndFrame    = work->mPath->GetAnimEndFrame();
	work->mSpeed       = 1.0f;
	work->_B8          = 0;
	work->mTimeLeft    = work->mTimeLimit;
	f32 aimX           = work->mParams == NULL ? 0.0f : (s32)ReadResourceOffset(work->mParams) / 100.0f;
	f32 aimY           = work->mParams == NULL ? 20.0f : (s32)ReadResourceOffset(work->mParams + 4) / 100.0f;
	f32 aimZ           = work->mParams == NULL ? 170.0f : (s32)ReadResourceOffset(work->mParams + 8) / 100.0f;
	work->mAim.mPos.x  = aimX;
	work->mAim.mPos.y  = aimY;
	work->mAim.mPos.z  = aimZ;
	work->mAim.mTarget = NULL;
	work->mLastTarget  = NULL;
	for (s32 i = 0; i < 5; i++) {
		work->mShots.mShots[i].mActive        = false;
		work->mShots.mShots[i].mResult.mFlags = 0;
	}
	work->mShots.mHitStreak = work->mShots.mMissStreak = 0;
}

// NONMATCHING: the globals' base registers differ.
extern "C" void StartFighter(XObj* body, XObj* path, XObj* extra)
{
	if (body == NULL || path == NULL) {
		return;
	}
	shotEvents.mFlags = 0;
	Fighter_Init(&fighterWork, body, path, extra);
	matoList.mCount      = 0;
	matoList.mScore      = 0;
	matoList.mFrameCount = 0;
	matoList.mProgress   = 0.0f;
	matoList.mTimeLeft   = 6000;
	matoList.mDestroyed  = NULL;
	gGame.GetPlayer()->LockControl();
	gGame.mMotionControlCamera.ChangeAction(&fighterCamera);
	Vec eye;
	eye.x = 0.0f;
	eye.y = 40.0f;
	eye.z = -180.0f;
	fighterCamera.SetEyeOffset(eye);
	Vec interest;
	interest.x = 0.0f;
	interest.y = 0.0f;
	interest.z = 120.0f;
	fighterCamera.SetInterestOffset(interest);
	fighterCamera.SetTargetMtx(fighterWork.mBodyMtx);
	fireHoldFrames           = 0;
	lbl_5_bss_0              = 0;
	panels.mLowerState       = 0;
	panels.mCenterState      = 0;
	panels.mLowerOpen        = 0.0f;
	panels.mCenterOpen       = 0.0f;
	panels.mLowerFrame       = 0;
	panels.mCenterFrame      = 0;
	panels.mLowerFrameTimer  = 6;
	panels.mCenterFrameTimer = 6;
	panels.mCenterVariant    = 0;
}

extern "C" void DrawScoreHud(u32 score, u32 time, u32 gauge);
extern "C" void FighterAim_Draw(FighterAim* aim, CCamera* camera, Mtx fighterMtx);
extern "C" void FighterPanels_Draw(FighterPanels* fade);

extern "C" void DrawFighterStage(void)
{
	if (fighterWork.mBody == NULL) {
		return;
	}
}

// NONMATCHING: the counter and the shot cursor swap registers.
extern "C" void DrawShots(void)
{
	if (fighterWork.mBody == NULL) {
		return;
	}
	Shot* entry = fighterWork.mShots.mShots;
	for (u32 i = 0; i < 5; i++, entry++) {
		entry->Draw();
	}
}

// NONMATCHING: the globals' base registers differ.
extern "C" void DrawFighterHud(void)
{
	if (fighterWork.mBody == NULL) {
		return;
	}
	Vec aim;
	aim.x            = fighterWork.mAim.mPos.x;
	aim.y            = fighterWork.mAim.mPos.y;
	aim.z            = fighterWork.mAim.mPos.z;
	matoList.mAimPos = aim;
	for (s32 i = 0; i < matoList.mCount; i++) {
		matoList.mMatos[i].Update();
	}
	DrawScoreHud(matoList.mScore, matoList.mTimeLeft, 100.0f * matoList.mProgress);
	FighterAim_Draw(&fighterWork.mAim, &gGame.mMotionControlCamera.mCamera, fighterWork.mBodyMtx);
	FighterPanels_Draw(&panels);
}

extern "C" void SetSpeedRateTable(u8* rates)
{
	fighterWork.mSpeedRates = rates;
}

// NONMATCHING: retail calls SetParams out of line; this build inlines it.
extern "C" void SetFighterParams(u8* data)
{
	fighterWork.SetParams(data);
	matoList.mKindPoints[0] = ReadResourceOffset(data + 0x24);
	matoList.mKindPoints[1] = ReadResourceOffset(data + 0x28);
}

void Fighter::SetParams(u8* data)
{
	mParams       = data;
	mMinSpeed     = (s32)ReadResourceOffset(data + 0x10) / 100.0f;
	mMaxSpeed     = (s32)ReadResourceOffset(data + 0x14) / 100.0f;
	mAccel        = (s32)ReadResourceOffset(data + 0x18) / 100.0f;
	mFireSlowdown = (s32)ReadResourceOffset(data + 0x1C) / 100.0f;
	mTimeLimit    = ReadResourceOffset(data + 0x20) * 60 + 59;
}

// NONMATCHING: retail builds the origin as a CVec, stores the offset's floats one by one, copies the aim point into the
// offset to transform it and passes item, not NULL; the battery cost's conversion uses f1 and f2 the other way round.
extern "C" void Fighter_Fire(Fighter* work, s32 batteryCost)
{
	Mato* item = work->mAim.mTarget;
	Vec offset = { 0.0f, 10.0f, 0.0f };
	Vec origin;

	PSMTXMultVec(work->mBodyMtx, &offset, &origin);
	if (item == NULL) {
		Vec destination;
		PSMTXMultVec(work->mBodyMtx, &work->mAim.mPos, &destination);
		work->mShots.Add(origin, destination, NULL);
	} else {
		item->mShotsLeft--;
		if (item->mShotsLeft <= 0) {
			item->mPending = true;
		}
		work->mLastTarget = NULL;
		work->mShots.Add(origin, item->GetPos(), item);
	}
	Params* params = &gGame.GetPlayer()->mParams;
	params->SetBattery(params->mBattery - batteryCost);
	work->mSpeed -= work->mFireSlowdown;
	if (work->mSpeed < work->mMinSpeed) {
		work->mSpeed = work->mMinSpeed;
	}
}

extern "C" void Fighter_Update(Fighter* work, u32 dt)
{
	Mtx rot;
	Mtx scale;
	Mtx offset;
	f32 rate;

	work->mTimeLeft -= dt;
	PSMTXScale(scale, 0.5f, 0.5f, 0.5f);
	PSMTXConcat(work->mPath->GetWorldMtx(2), scale, work->mBodyMtx);
	work->mBody->SetBaseMtx(work->mBodyMtx);
	Vec zero;
	zero.x = zero.y = zero.z = 0.0f;
	PSMTXMultVec(work->mBodyMtx, &zero, &work->mPos);
	PSMTXRotRad(rot, 'Y', work->mPlayerRotY);
	PSMTXTrans(offset, 0.0f, -1.89f, -7.16f);
	PSMTXConcat(offset, rot, offset);
	PSMTXConcat(work->mBody->GetWorldMtx(1), offset, work->mPlayerMtx);
	gGame.GetPlayer()->SetBaseMtx(work->mPlayerMtx);
	if (work->mExtra != NULL) {
		PSMTXTrans(offset, 0.0f, 4.11f, -1.0f);
		PSMTXConcat(work->mBodyMtx, offset, work->mExtraMtx);
		work->mExtra->SetBaseMtx(work->mExtraMtx);
	}
	work->mSpeed += dt * work->mAccel / 60.0f;
	if (work->mMaxSpeed < work->mSpeed) {
		work->mSpeed = work->mMaxSpeed;
	}
	work->mPrevFrame = work->mFrame;
	if (work->mSpeedRates == NULL) {
		rate = 0.0f;
	} else {
		rate = work->mSpeedRates[(s32)work->mFrame] / 100.0f;
		if (rate <= 0.0f) {
			rate = 1.0f;
		}
		if (2.5f < rate) {
			rate = 2.5f;
		}
	}
	work->mFrame += work->mSpeed * rate;
	work->mPath->SetAnim(0, TRUE, work->mFrame, 1.0f, 0.0f, 15.0f);
	ShotList_Update(&work->mShots, dt);
}

extern "C" void SetSoundCueTable(u8* data)
{
	soundCueTable = data;
}

extern "C" f32 GetFighterProgress(void)
{
	return matoList.mProgress;
}

extern "C" u32 GetTimeLeft(void)
{
	return matoList.mTimeLeft;
}

extern "C" s32 GetScore(void)
{
	return matoList.mScore;
}

extern "C" s32 TakeDestroyedMatoId(void)
{
	s32 ret             = matoList.mDestroyed != NULL ? matoList.mDestroyed->mId : -1;
	matoList.mDestroyed = NULL;
	return ret;
}

// NONMATCHING: retail loads the flags a second time before the first test.
extern "C" s32 GetShotEvent(void)
{
	s32 ret = 0;
	if (shotEvents.mFlags & 4) {
		ret = 3;
	} else if (shotEvents.mFlags & 8) {
		ret = 4;
	} else if (shotEvents.mFlags & 1) {
		ret = 1;
	} else if (shotEvents.mFlags & 2) {
		ret = 2;
	}
	return ret;
}

extern "C" void EndFighter(void)
{
	if (fighterWork.mBody == NULL) {
		return;
	}
	gGame.GetPlayer()->RestoreControl();
	gGame.GetPlayer()->ClearBaseMtx();
	gGame.mMotionControlCamera.ChangeAction(gGame.mMotionControlCamera.mPrevAction);
	if (IsWiiSfxPlaying(&gGame.mSound, 0x2B3)) {
		StopWiiSfx(&gGame.mSound, 0x2B3, 0.0f);
	}
	if (fighterWork.mBody != NULL) {
		fighterWork.mBody->ClearBaseMtx();
		if (fighterWork.mExtra != NULL) {
			fighterWork.mExtra->ClearBaseMtx();
		}
	}
	pilotNwing.mCarriedObj->ClearBaseMtx();
	if (pilotNwing.mAttachedObj0 != NULL) {
		pilotNwing.mAttachedObj0->ClearBaseMtx();
	}
	if (pilotNwing.mAttachedObj1 != NULL) {
		pilotNwing.mAttachedObj1->ClearBaseMtx();
	}
	fighterWork.mBody = fighterWork.mPath = fighterWork.mExtra = NULL;
	pilotNwing.mCarriedObj = pilotNwing.mPathObj = NULL;
}

extern "C" void InitPilotNwing(XObj* carried, XObj* path, XObj* attached0, XObj* attached1)
{
	if (carried == NULL || path == NULL) {
		return;
	}
	pilotNwing.mCarriedObj   = carried;
	pilotNwing.mPathObj      = path;
	pilotNwing.mAttachedObj0 = attached0;
	pilotNwing.mAttachedObj1 = attached1;
	carried->mStatus.mFlags |= 0x10000ULL;
	pilotNwing.mPathObj->mStatus.mFlags &= ~0x10000ULL;
	pilotNwing.mAttachedObj0->mStatus.mFlags |= 0x10000ULL;
	pilotNwing.mAttachedObj1->mStatus.mFlags |= 0x10000ULL;
	pilotNwing.mAnimFrame = 0.0f;
	pilotNwing._A4        = 1.0f;
}

extern "C" void ShowLowerPanel(bool on)
{
	if (on) {
		panels.mLowerState = 1;
		panels.mLowerFrame = 0;
	} else {
		panels.mLowerState = 2;
	}
}

extern "C" void ShowCenterPanel(bool on, s32 variant)
{
	if (on) {
		panels.mCenterState   = 1;
		panels.mCenterFrame   = 0;
		panels.mCenterVariant = variant;
	} else {
		panels.mCenterState = 2;
	}
}

f32 captionShadowX[4] = { -2.0f, 2.0f, 2.0f, -2.0f };
f32 captionShadowY[4] = { -2.0f, -2.0f, 2.0f, 2.0f };

static inline void DrawCaption(s32 id, f32 x, f32 y, f32 scale)
{
	const f32 size = 20.0f;
	f32 width      = scale * (MeasureGameTextWidth(&gGame.mGs, GetLocalizedInterfaceText(id), TRUE, size) - 4.0f);
	DrawGsQuad(&gGame.mGs, 0xFF, 0xFF, 0xFF, 0xFF, x, y, 0.0f, width, 12.0f, 0.0f, 0.0f, 0.0f);
	f32 left = x - MeasureGameTextWidth(&gGame.mGs, GetLocalizedInterfaceText(id), TRUE, size) * 0.5f;
	f32 top  = y - size * 0.5f - 3.0f;
	for (s32 i = 0; i < 4; i++) {
		DrawGsProportionalTextFormat(&gGame.mGs, 0xFF, GetLocalizedInterfaceText(id), left + captionShadowX[i], top + captionShadowY[i],
		                             0.0f, size * scale, size * scale);
	}
	DrawGsProportionalTextFormat(&gGame.mGs, -1, GetLocalizedInterfaceText(id), left, top, 0.0f, size * scale, size * scale);
}

static inline void PilotNwing_Update(PilotNwing* link, f32 animFrame)
{
	Mtx scale;
	Mtx attach;

	PSMTXScale(scale, 0.5f, 0.5f, 0.5f);
	PSMTXConcat(link->mPathObj->GetWorldMtx(2), scale, link->mCarriedMtx);
	link->mCarriedObj->SetBaseMtx(link->mCarriedMtx);
	link->mAnimFrame = animFrame;
	link->mPathObj->SetAnim(0, TRUE, link->mAnimFrame, 1.0f, 0.0f, 15.0f);
	if (link->mAttachedObj0 != NULL) {
		PSMTXTrans(attach, 0.0f, -1.89f, -1.0f);
		PSMTXConcat(link->mCarriedMtx, attach, link->mAttachedMtx0);
		link->mAttachedObj0->SetBaseMtx(link->mAttachedMtx0);
	}
	if (link->mAttachedObj1 != NULL) {
		PSMTXTrans(attach, 0.0f, -1.89f, -7.16f);
		PSMTXConcat(link->mCarriedMtx, attach, link->mAttachedMtx1);
		link->mAttachedObj1->SetBaseMtx(link->mAttachedMtx1);
	}
}

// NONMATCHING: the globals' base and index registers and the branch layout of the cue table's null test differ, and retail
// tests the found target for NULL a second time before it compares it with the last one.
extern "C" void UpdateFighter(u32 dt)
{
	if (fighterWork.mBody == NULL) {
		return;
	}
	shotEvents.mFlags = 0;
	CPad pad(0);
	if (pad.mPad->mButton & 0x0001000000000010ULL) {
		if (pad.mPad->mTrigger & 0x0001000000000010ULL) {
			Fighter_Fire(&fighterWork, 1);
		}
		fireHoldFrames++;
	} else {
		if (fireHoldFrames >= 20) {
			Fighter_Fire(&fighterWork, 10);
		}
		fireHoldFrames = 0;
	}
	fighterWork.mPlayerRotY = -80.0f * DEG2RAD * pad.mPad->mStick.x;
	Fighter_Update(&fighterWork, dt);
	PilotNwing_Update(&pilotNwing, fighterWork.mFrame);
	matoList.mProgress = fighterWork.mFrame / fighterWork.mEndFrame;
	matoList.mTimeLeft = fighterWork.mTimeLeft / 60;
	matoList.mFrameCount++;
	for (s32 i = 0; i < matoList.mCount; i++) {
		Mato* item = &matoList.mMatos[i];
		if (!item->mOnScreen) {
			item->mOnScreenTime = 0;
		} else {
			if (item->mOnScreenTime >= 15) {
				item->mMarkerColor = 0xFF0000C8;
			} else {
				item->mMarkerColor = 0xFFFFFF50;
			}
			item->mMarkerPhase += 1.0f;
		}
	}
	if (!IsWiiSfxPlaying(&gGame.mSound, 0x2B5) && 0.01f < fighterWork.mFrame / fighterWork.mEndFrame) {
		Vec pos;
		Mato* best = NULL;
		f32 bestDist;
		fighterWork.SetTarget(NULL);
		pos = fighterWork.mAim.mPos;
		PSMTXMultVec(fighterWork.mBodyMtx, &pos, &pos);
		for (s32 i = 0; i < matoList.mCount; i++) {
			Mato* item = &matoList.mMatos[i];
			if (!(item->mObj->mStatus.mFlags & 0x10000ULL) || item->mShotsLeft <= 0) {
				continue;
			}
			CVec itemPos = item->GetPos();
			f32 dist     = PSVECDistance(&itemPos, &pos);
			f32 range;
			if (fighterWork.mParams == NULL) {
				range = 75.0f;
			} else {
				range = (s32)ReadResourceOffset(fighterWork.mParams + 0xC) / 100.0f;
			}
			if (range < dist) {
				continue;
			}
			if (best == NULL || dist < bestDist) {
				best     = item;
				bestDist = dist;
			}
		}
		if (best != NULL && !best->mPending) {
			if (fighterWork.mLastTarget != best) {
				PlayWiiSoundEffect(&gGame.mSound, 0x2B5, 1.0f, 0.0f);
			}
			fighterWork.SetTarget(best);
		}
	}
	FighterPanels_Update(&panels, dt);
	for (s32 i = 0; i < (s32)ReadOptionalResourceOffset(&soundCueTable[i * 8]); i++) {
		s32 frame = ReadOptionalResourceOffset(&soundCueTable[i * 8]);
		s32 id    = ReadOptionalResourceOffset(&soundCueTable[i * 8 + 4]);
		if (fighterWork.mPrevFrame < (f32)frame && (f32)frame <= fighterWork.mFrame) {
			PlayWiiSoundEffect(&gGame.mSound, id, 1.0f, 0.0f);
		}
	}
}

// NONMATCHING: the float registers and their scheduling differ.
extern "C" void FighterAim_Draw(FighterAim* aim, CCamera* camera, Mtx fighterMtx)
{
	Vec pos;
	Vec ring[65];
	f32 cx;
	f32 cy;
	s32 k;
	s32 i;
	s32 j;

	if (!IsWiiSfxPlaying(&gGame.mSound, 0x2B5) && aim->mTarget == NULL) {
		return;
	}
	if (aim->mTarget != NULL && (!aim->mTarget->mOnScreen || aim->mTarget->mPending)) {
		return;
	}
	PSMTXMultVec(fighterMtx, &aim->mPos, &pos);
	GXProject(pos.x, pos.y, pos.z, (const float(*)[4])camera->mViewMtx, camera->mProjParams, camera->mViewport, &aim->mScreenX,
	          &aim->mScreenY, &aim->mScreenZ);
	if (aim->mTarget == NULL) {
		cx = aim->mScreenX;
		cy = aim->mScreenY;
	} else {
		cx = aim->mTarget->mScreenX;
		cy = aim->mTarget->mScreenY;
	}
	gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
	gGame.mGs.mCurRenderState->SetLineWidth(12, (GXTexOffset)5);
	for (i = 9; i > 0; i--) {
		reticleSpin[i] = reticleSpin[i - 1];
	}
	reticleSpin[0]   = 0.0f;
	f32 size         = 200.0f;
	f32 scale        = 0.6f;
	u32 alpha        = 255;
	f32 innerRadius0 = scale * (size / 6.0f * 0.5f);
	f32 outerRadius  = scale * (size * 0.5f * 0.5f);
	for (k = 0; k < 2; k++) {
		f32 radiusX;
		f32 radiusY;
		f32 innerRadiusX;
		f32 innerRadiusY;
		s32 spokeColor;
		if (k == 0) {
			radiusX = innerRadius0;
			radiusY = innerRadius0;
		} else {
			radiusX = outerRadius;
			radiusY = outerRadius;
		}
		for (i = 0; i < 65; i++) {
			f32 s     = sin(0.09817477f * i);
			f32 c     = cos(0.09817477f * i);
			ring[i].x = s * radiusX + cx;
			ring[i].y = c * radiusY + cy;
			ring[i].z = 0.0f;
		}
		DrawGsLineStrip(&gGame.mGs, ring, -1, 65);
		innerRadiusX = radiusX - 10.0f;
		innerRadiusY = radiusY - 10.0f;
		spokeColor   = -1;
		for (j = 0; j < 10; j++) {
			for (i = 0; i < 5; i++) {
				f32 s = sin(HALF_PI * i + reticleSpin[j]);
				f32 c = cos(HALF_PI * i + reticleSpin[j]);
				DrawGsLineSegment(&gGame.mGs, 0, s * radiusX + cx, c * radiusY + cy, 0.0f, spokeColor, s * innerRadiusX + cx,
				                  c * innerRadiusY + cy, 0.0f, spokeColor);
			}
			spokeColor = 0xFFFFFF00 | (u8)(s32)(0.5f * ((f32)alpha * (10 - j) / 10.0f));
		}
	}
	{
		CTexObj tex;
		static s32 frame = 0;
		frame++;
		for (i = 0; i < 4; i++) {
			f32 angle = HALF_PI * i;
			f32 ds    = sin(DEG2RAD * ((frame * 24) % 360));
			f32 dist  = outerRadius + 3.0f * ds;
			f32 x     = dist * (f32)sin(angle) + cx;
			f32 y     = dist * (f32)cos(angle) + cy;
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			gGame.mTpl.mTex.Init(&gGame.mTpl.mPalette->descriptorArray[129], 0);
			tex   = gGame.mTpl.mTex;
			f32 w = 1.1f * GXGetTexObjWidth(&tex);
			f32 h = GXGetTexObjHeight(&tex);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, h, 0.0f, 0.0f, angle);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
		}
	}
}

// NONMATCHING: the safe-screen positions and the half-opening values are scheduled differently, and retail
// duplicates the center-panel texture init across the mCenterVariant == 0 branch.
extern "C" void FighterPanels_Draw(FighterPanels* fade)
{
	CTexObj tex;
	f32 scale  = 1.0f;
	f32 offset = 0.0f;
	if (!IsStage("stage02")) {
		return;
	}
	for (s32 i = 0; i < 48; i++) {
		XObjActor3* obj = (XObjActor3*)gGame.mXObjs.mPools[5].Get(i);
		if (obj->GetKind() != 0x149 || !obj->mPanelTpl.mBound) {
			continue;
		}
		f32 x;
		if (fade->mLowerOpen > 0.0f) {
			f32 y;
			obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[10], 0);
			tex      = obj->mPanelTpl.mTex;
			f32 w    = 1.1f * (scale * GXGetTexObjWidth(&tex));
			f32 half = fade->mLowerOpen * (scale * GXGetTexObjHeight(&tex));
			x        = 84.0f + (offset + gScreenSafeLeft);
			y        = 140.0f + (150.0f + (offset + gScreenSafeTop)) - 32.0f;
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, half, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[fade->mLowerFrame + 25], 0);
			tex   = obj->mPanelTpl.mTex;
			w     = 1.1f * (scale * GXGetTexObjWidth(&tex));
			f32 h = fade->mLowerOpen * (scale * GXGetTexObjHeight(&tex));
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[11], 0);
			tex        = obj->mPanelTpl.mTex;
			f32 top    = y - half * 0.5f;
			f32 bottom = y + half * 0.5f;
			w          = 1.1f * (scale * GXGetTexObjWidth(&tex));
			h          = scale * GXGetTexObjHeight(&tex);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, top, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, bottom, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
		}
		if (fade->mCenterOpen > 0.0f) {
			f32 y;
			obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[8], 0);
			tex      = obj->mPanelTpl.mTex;
			f32 w    = 1.1f * (scale * GXGetTexObjWidth(&tex));
			f32 half = fade->mCenterOpen * (scale * GXGetTexObjHeight(&tex));
			x        = 84.0f + (offset + gScreenSafeLeft);
			y        = 150.0f + (offset + gScreenSafeTop);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, half, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			s32 frame = fade->mCenterFrame + (fade->mCenterVariant == 0 ? 12 : 18);
			obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[frame], 0);
			tex   = obj->mPanelTpl.mTex;
			w     = 1.1f * (scale * GXGetTexObjWidth(&tex));
			f32 h = fade->mCenterOpen * (scale * GXGetTexObjHeight(&tex));
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[9], 0);
			tex        = obj->mPanelTpl.mTex;
			f32 top    = y - half * 0.5f;
			f32 bottom = y + half * 0.5f;
			w          = 1.1f * (scale * GXGetTexObjWidth(&tex));
			h          = scale * GXGetTexObjHeight(&tex);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, top, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
			DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, bottom, 0.0f, w, h, 0.0f, 0.0f, 0.0f);
			gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
		}
	}
}

// the stage02 score, time and gauge panels, drawn from the timer actor's panel TPL
// NONMATCHING: retail's stack frame is 0x300 bytes larger and the float registers differ.
extern "C" void DrawScoreHud(u32 score, u32 time, u32 gauge)
{
	CTexObj tex;
	if (time >= 100) {
		time = 99;
	}
	if (!IsStage("stage02")) {
		return;
	}
	for (s32 i = 0; i < 48; i++) {
		XObjActor3* obj = (XObjActor3*)gGame.mXObjs.mPools[5].Get(i);
		if (obj->GetKind() != 0x149) {
			continue;
		}
		if (!obj->mPanelTpl.mBound) {
			return;
		}
		f32 scale  = 1.0f;
		f32 offset = 0.0f;

		// score label, at the right edge
		obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[3], 0);
		tex   = obj->mPanelTpl.mTex;
		f32 w = scale * GXGetTexObjWidth(&tex);
		u16 h = GXGetTexObjHeight(&tex);
		f32 x = (offset + gScreenSafeRight) - w * 0.5f - 24.0f;
		f32 y = 10.0f + (offset + gScreenSafeTop);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
		DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, scale * h, 0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
		DrawCaption(0x5B, x, y, scale);

		// score digits
		obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[1], 0);
		tex        = obj->mPanelTpl.mTex;
		f32 digitY = 28.0f + y;
		f32 left   = 20.0f + (x - 12.0f - 88.0f);
		s32 tw     = GXGetTexObjWidth(&tex) / 11;
		f32 dw     = 0.8f * (scale * tw);
		u16 th     = GXGetTexObjHeight(&tex);
		f32 dh     = 0.8f * (scale * th);
		PSMTXScale(tex.mTexMtx.mMtx[2], 0.09090909f, 1.0f, 1.0f);
		tex.mTexMtx.mDirty = TRUE;
		for (s32 d = 0; d < 4; d++) {
			f32 p = 1.0f;
			if (d > 0) {
				for (s32 k = 0; k < d; k++) {
					p *= 10.0f;
				}
			}
			s32 digit = score / p;
			if (d == 0 || digit != 0) {
				digit %= 10;
				PSMTXTrans(tex.mTexMtx.mMtx[0], digit * 0.09090909f, 0.0f, 0.0f);
				tex.mTexMtx.mDirty = TRUE;
				gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
				u32 top    = (u32)(255.0f * scale) | 0xFAE0CF00;
				u32 bottom = (u32)(255.0f * scale) | 0xE9813A00;
				DrawGsTexturedQuad(&gGame.mGs, &tex, top, top, bottom, bottom, 7.0f * dw + (left - d * dw) - 32.0f * scale, digitY, 0.0f,
				                   dw, dh, 0.0f, 0.0f, 0.0f);
				gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			}
		}

		// time label, centred
		obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[4], 0);
		tex = obj->mPanelTpl.mTex;
		x   = offset + gPointerScreenWidth / 2;
		y   = 10.0f + (offset + gScreenSafeTop);
		w   = scale * GXGetTexObjWidth(&tex);
		h   = GXGetTexObjHeight(&tex);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
		DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, scale * h, 0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
		DrawCaption(0x5C, x, y, scale);

		// time digits and the colon behind them
		obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[1], 0);
		tex    = obj->mPanelTpl.mTex;
		tw     = GXGetTexObjWidth(&tex) / 11;
		dw     = 1.4f * (scale * tw);
		th     = GXGetTexObjHeight(&tex);
		left   = x - 144.0f - 45.0f - 16.0f - 5.0f + 11.0f;
		digitY = 36.0f + y;
		dh     = 1.4f * (scale * th);
		PSMTXScale(tex.mTexMtx.mMtx[2], 0.09090909f, 1.0f, 1.0f);
		tex.mTexMtx.mDirty = TRUE;
		for (s32 d = 0; d < 2; d++) {
			f32 p = 1.0f;
			if (d > 0) {
				for (s32 k = 0; k < d; k++) {
					p *= 10.0f;
				}
			}
			s32 digit = time / p;
			if (d == 0 || digit != 0) {
				digit %= 10;
				PSMTXTrans(tex.mTexMtx.mMtx[0], digit * 0.09090909f, 0.0f, 0.0f);
				tex.mTexMtx.mDirty = TRUE;
				gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
				u32 top    = (u32)(255.0f * scale) | 0xFFFFFF00;
				u32 bottom = (u32)(255.0f * scale) | 0x1F33FF00;
				DrawGsTexturedQuad(&gGame.mGs, &tex, top, top, bottom, bottom, 7.0f * dw + (left - d * (dw - 8.0f * scale)) - 32.0f * scale,
				                   digitY, 0.0f, dw, dh, 0.0f, 0.0f, 0.0f);
				gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
			}
		}
		tw     = GXGetTexObjWidth(&tex) / 11;
		dw     = 1.4f * (scale * tw);
		th     = GXGetTexObjHeight(&tex);
		left   = x - 144.0f - 45.0f - 16.0f - 5.0f + 11.0f;
		digitY = 36.0f + y;
		dh     = 1.4f * (scale * th);
		PSMTXTrans(tex.mTexMtx.mMtx[0], 0.90909094f, 0.0f, 0.0f);
		tex.mTexMtx.mDirty = TRUE;
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
		u32 top    = (u32)(255.0f * scale) | 0xFFFFFF00;
		u32 bottom = (u32)(255.0f * scale) | 0x1F33FF00;
		s32 lead   = 2;
		if (time < 10) {
			lead = 1;
		}
		DrawGsTexturedQuad(&gGame.mGs, &tex, top, top, bottom, bottom, 7.0f * dw + (left - lead * (dw - 8.0f * scale)) - 32.0f * scale,
		                   digitY, 0.0f, dw, dh, 0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);

		// the third label, at the left edge, and its gauge
		obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[5], 0);
		tex = obj->mPanelTpl.mTex;
		w   = scale * GXGetTexObjWidth(&tex);
		h   = GXGetTexObjHeight(&tex);
		x   = 84.0f + (offset + gScreenSafeLeft);
		y   = 14.0f + (offset + gScreenSafeTop);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
		DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, y, 0.0f, w, scale * h, 0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
		DrawCaption(0x5D, x, y, scale);

		obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[6], 0);
		tex        = obj->mPanelTpl.mTex;
		f32 gaugeY = 28.0f + y;
		f32 gaugeW = scale * GXGetTexObjWidth(&tex);
		h          = GXGetTexObjHeight(&tex);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
		DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, x, gaugeY, 0.0f, gaugeW, scale * h, 0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);

		obj->mPanelTpl.mTex.Init(&obj->mPanelTpl.mPalette->descriptorArray[7], 0);
		tex       = obj->mPanelTpl.mTex;
		f32 markX = x - gaugeW * 0.5f + gauge * gaugeW / 100.0f;
		gaugeY    = 28.0f + y;
		w         = scale * GXGetTexObjWidth(&tex);
		h         = GXGetTexObjHeight(&tex);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
		DrawGsTexturedQuad(&gGame.mGs, &tex, -1, -1, -1, -1, markX, gaugeY, 0.0f, w, scale * h, 0.0f, 0.0f, 0.0f);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
		return;
	}
}

s32 fireHoldFrames;
u8* soundCueTable;
u8 lbl_5_bss_0;
