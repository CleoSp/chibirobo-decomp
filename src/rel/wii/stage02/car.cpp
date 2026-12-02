#include "game/wii/cgame.h"
#include "game/wii/ccameraaction.h"
#include "game/wii/xobjchr.h"

static u8 carsStarted;
static u32 carCameraTrailIndex;
static u8* carParams;
static u8* carSoundCues;

// retail tests the pointer after the offset is added (addic. and beq at 0x80176688) and adds the bytes, so the
// GameCube's ReadS32LE(data, offset), which tests data, would read differently
inline s32 ReadS32LE(u8* p)
{
	if (p != NULL) {
		return p[0] + p[1] * 0x100 + p[2] * 0x10000 + p[3] * 0x1000000;
	}
	return 0;
}

namespace Car {

class CCameraActionCar : public CInterfaceCameraAction {
public:
	CCameraActionCar()
	{
		mCarMtx           = NULL;
		mInterestOffset.x = mInterestOffset.y = mInterestOffset.z = 0.0f;
		mTarget.x = mTarget.y = mTarget.z = 0.0f;
	}
	virtual ~CCameraActionCar() { }
	void SetTarget(Vec pos) { mTarget = pos; }
	void SetOffset(Vec pos) { mInterestOffset = pos; }
	virtual void Update(u32 step);
	virtual u32 GetMode() { return 0; }
	virtual u32 GetCameraFlags() { return 11; }
	virtual f32 GetFollowDivisor() { return 0.1f; }

	MtxP mCarMtx;
	Vec mInterestOffset;
	Vec mTarget;
	u8 _5C[0xC];
};

void CCameraActionCar::Update(u32 step)
{
	if (mCarMtx != NULL) {
		SetFov(40.0f);
		Vec pos;
		PSMTXMultVec(mCarMtx, &mInterestOffset, &pos);
		SetInterest(pos);
	}
}

class CarRoot {
public:
	virtual void Update(u32 frames);
	virtual void Brake();
	virtual void Start();

	void Register(XObj* car, XObj* path, XObj* attached);

	XObj* mCar;
	XObj* mPath;
	XObj* mAttached;
	f32 mFrame;
	f32 mPrevFrame;
	f32 mSpeed;
	Mtx mCarMtx;
	Mtx mAttachedMtx;
	u8 mBraking;
	u8 mStarted;
};
STATIC_ASSERT(sizeof(CarRoot) == 0x80);

// NONMATCHING: the speed and the zero constant use other float registers.
void CarRoot::Update(u32 frames)
{
	if (mCar == NULL || mPath == NULL) {
		return;
	}
	Mtx scale;
	PSMTXScale(scale, 0.5f, 0.5f, 0.5f);
	PSMTXConcat(mPath->GetWorldMtx(1), scale, mCarMtx);
	mCar->SetBaseMtx(mCarMtx);
	if (mAttached != NULL) {
		Mtx m;
		PSMTXTrans(m, 3.75f, 5.0f, -1.0f);
		PSMTXConcat(mCarMtx, m, mAttachedMtx);
		mAttached->SetBaseMtx(mAttachedMtx);
	}
	if (mStarted) {
		mPrevFrame = mFrame;
		mFrame     = mSpeed * frames + mFrame;
	}
	mPath->SetAnim(0, TRUE, mFrame, 1.0f, 0.0f, 15.0f);
	if (!mBraking) {
		mCar->SetAnim(1, TRUE, mFrame, 1.0f, 0.0f, 15.0f);
		return;
	}
	if (0.0f < mSpeed) {
		f32 rate = mSpeed - ReadS32LE(carParams) / 1000.0f;
		if (rate < 0.0f) {
			rate = 0.0f;
		}
		mSpeed = rate;
	}
}

// NONMATCHING: the registers of the inlined PushAnim differ.
void CarRoot::Brake()
{
	mBraking = TRUE;
	mCar->SetAnim(2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	mCar->PushAnim(3, 0, 100);
}

inline void CarRoot::Register(XObj* car, XObj* path, XObj* attached)
{
	mCar      = car;
	mPath     = path;
	mAttached = attached;
	car->mStatus.mFlags |= 0x10000ULL;
	mPath->mStatus.mFlags &= ~0x10000ULL;
	mFrame     = 0.0f;
	mPrevFrame = 0.0f;
	mSpeed     = 1.0f;
	mBraking   = FALSE;
	mStarted   = FALSE;
}

class PlayerCarRoot : public CarRoot {
public:
	virtual void Update(u32 frames);
	virtual void Start();
	virtual void Clear();

	f32 mBrakeFrame;
};
STATIC_ASSERT(sizeof(PlayerCarRoot) == 0x84);

void PlayerCarRoot::Clear()
{
	mPath       = NULL;
	mCar        = NULL;
	mBrakeFrame = 0.0f;
}

void PlayerCarRoot::Start()
{
	mStarted = TRUE;
	PlayWiiSoundEffect(&gGame.mSound, 0x2BC, 1.0f, 0.0f);
}

void CarRoot::Start()
{
	mStarted = TRUE;
}

// NONMATCHING: this and the cue offset swap r30 and r31, and the frame compares use other float registers.
void PlayerCarRoot::Update(u32 frames)
{
	CarRoot::Update(frames);
	if (!mStarted) {
		return;
	}
	CPad pad(0);
	if (!mBraking && (pad.mPad->mTrigger & 0x0002000000000020ULL)) {
		Brake();
		mBrakeFrame = mFrame;
		StopWiiSfx(&gGame.mSound, 0x2BC, 0.0f);
		if (mBrakeFrame < ReadS32LE(carParams + 8)) {
			PlayWiiSoundEffect(&gGame.mSound, 0x2BD, 1.0f, 0.0f);
		} else {
			PlayWiiSoundEffect(&gGame.mSound, 0x2C0, 1.0f, 0.0f);
		}
	}
	for (s32 i = 0; ReadS32LE(carSoundCues + i * 8) > 0; i++) {
		s32 frame = ReadS32LE(carSoundCues + i * 8);
		u32 id    = ReadS32LE(carSoundCues + (i * 2 + 1) * 4);
		if (mPrevFrame < frame && frame <= mFrame) {
			PlayWiiSoundEffect(&gGame.mSound, id, 1.0f, 0.0f);
			if (id == 0x2CE) {
				FadeOutGameSfx(&gGame.mSound, 0xFF0000, 0.1f);
			} else if (id == 0x2BE) {
				StopWiiSfx(&gGame.mSound, 0x2CE, 0.0f);
			}
		}
	}
	if (ReadS32LE(carParams + 4) <= mFrame) {
		mSpeed = 1.0f;
		if (mBraking && mCar->GetAnimId() != 4) {
			mCar->SetAnim(4, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
		}
	}
}

static CCameraActionCar carCamera;
static PlayerCarRoot playerCar;
static CarRoot racerCar;

void Init(void)
{
	playerCar.mPath       = NULL;
	playerCar.mCar        = NULL;
	playerCar.mBrakeFrame = 0.0f;
	racerCar.mPath        = NULL;
	racerCar.mCar         = NULL;
	carsStarted           = 0;
	carCameraTrailIndex   = 0;
	carParams             = NULL;
}

} // namespace Car

static Vec carCameraTrail[32];

extern "C" s32 RegisterCar(XObj* car, XObj* path, XObj* attached)
{
	if (Car::playerCar.mCar == NULL) {
		Car::playerCar.Register(car, path, attached);
		return 1;
	}
	if (Car::racerCar.mCar == NULL) {
		Car::racerCar.Register(car, path, attached);
		return 2;
	}
	return 0;
}

extern "C" void StartCarCamera(void)
{
	gGame.GetPlayer()->LockControl();
	gGame.mMotionControlCamera.ChangeAction(&Car::carCamera);
	Vec v;
	v.x = 0.0f;
	v.y = 30.0f;
	v.z = -120.0f;
	Car::carCamera.SetTarget(v);
	v.x = 0.0f;
	v.y = 0.0f;
	v.z = 60.0f;
	Car::carCamera.SetOffset(v);
	Car::carCamera.mCarMtx = Car::playerCar.mCarMtx;
}

extern "C" void StartCars(void)
{
	carsStarted = TRUE;
	Car::playerCar.Start();
	Car::racerCar.Start();
}

// NONMATCHING: the frame compares and the inlined PushAnim use other registers, and retail stores the trail point's z first.
extern "C" void UpdateCars(u32 frames)
{
	CPad pad(0);
	if (!carsStarted) {
		frames = 0;
	}
	if (Car::playerCar.mCar == NULL) {
		return;
	}
	if (Car::racerCar.mCar == NULL) {
		return;
	}
	Car::playerCar.Update(frames);
	Car::racerCar.Update(frames);
	bool done;
	if (!Car::playerCar.mStarted) {
		done = false;
	} else {
		done = ReadS32LE(carParams + 4) <= Car::playerCar.mFrame;
	}
	if (done) {
		Car::carCamera.mCarMtx = NULL;
	} else {
		Vec pos;
		pos.x = 0.0f;
		pos.y = 20.0f;
		pos.z = 0.0f;
		PSMTXMultVec(Car::playerCar.mCarMtx, &pos, &pos);
		carCameraTrail[carCameraTrailIndex] = pos;
		s32 prev                            = carCameraTrailIndex - 10;
		if (prev < 0) {
			prev += 32;
		}
		CInterfaceCameraAction* cam = &Car::carCamera;
		cam->SetEye(carCameraTrail[prev]);
		if (++carCameraTrailIndex >= 32) {
			carCameraTrailIndex = 0;
		}
	}
	if (!Car::racerCar.mBraking && ReadS32LE(carParams + 0xC) <= Car::racerCar.mFrame) {
		Car::racerCar.Brake();
	}
}

extern "C" void DrawCarHud(u32 arg)
{
}

extern "C" void SetCarParams(u8* data)
{
	carParams = data;
}

extern "C" void SetCarSoundCues(u8* data)
{
	carSoundCues = data;
}

// NONMATCHING: retail turns the end frame comparison into a bool before it tests it.
extern "C" s32 GetPlayerCarResult(void)
{
	CPad pad(0);
	if (Car::playerCar.mBraking && Car::playerCar.mSpeed <= 0.0f) {
		return 1;
	}
	if (Car::playerCar.mPath->GetAnimEndFrame() <= Car::playerCar.mFrame) {
		return 2;
	}
	return 0;
}

// NONMATCHING: the operands of the multiplication are swapped.
extern "C" s32 GetPlayerCarFrame(void)
{
	return 100.0f * Car::playerCar.mFrame;
}

extern "C" void Terminate(void)
{
	Car::playerCar.mCar->ClearBaseMtx();
	if (Car::playerCar.mAttached != NULL) {
		Car::playerCar.mAttached->ClearBaseMtx();
	}
	Car::playerCar.mStarted = FALSE;
	Car::playerCar.mBraking = FALSE;
	Car::racerCar.mCar->ClearBaseMtx();
	if (Car::racerCar.mAttached != NULL) {
		Car::racerCar.mAttached->ClearBaseMtx();
	}
	Car::racerCar.mStarted = FALSE;
	Car::racerCar.mBraking = FALSE;
	gGame.GetPlayer()->RestoreControl();
	gGame.GetPlayer()->ClearBaseMtx();
	gGame.mMotionControlCamera.ChangeAction(gGame.mMotionControlCamera.mPrevAction);
	Car::Init();
}

extern "C" void RestoreDefaultCamera(void)
{
	gGame.GetPlayer()->ClearBaseMtx();
	gGame.mMotionControlCamera.ChangeAction(gGame.mMotionControlCamera.mPrevAction);
}
