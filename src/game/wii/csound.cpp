// the game's nw4r sound setup: the two loader threads, archive open/group load, the
// per-frame track fades and the 3D actor init, in front of cresfile.cpp
#include "game/wii/csound.h"
#include "game/wii/cthread.h"
#include "nw4r/snd/snd_SoundSystem.h"
#include "nw4r/snd/snd_SoundPlayer.h"
#include "Dolphin/ai.h"
#include "Dolphin/os.h"
#include "revolution/ax.h"
#include "revolution/mem.h"
#include <math.h>
#include <stdio.h>

extern MEMiHeapHead* gWiiGameHeap;

// the argument block both loader threads read
struct CSoundLoaderArgs {
	CSound* mOwner; // _00
	u32 mArg1;      // _04
	u32 mArg2;      // _08
	u32 _0C;
};

static CThread sLoader;              // 0x8059FF80
static u8* sLoaderStack;             // 0x805A28A8
static CSoundLoaderArgs sLoaderArgs; // 0x805A02A8

static void* OpenArchiveThreadProc(void* arg)
{
	CSoundLoaderArgs* args = (CSoundLoaderArgs*)arg;
	args->mOwner->OpenArchive((const char*)args->mArg1, args->mArg2);
	return NULL;
}

static void* LoadGroupThreadProc(void* arg)
{
	CSoundLoaderArgs* args = (CSoundLoaderArgs*)arg;
	CSound* owner          = args->mOwner;
	owner->LoadGroup(args->mArg1);
	return NULL;
}

BOOL CSound::OpenArchiveFile(const char* path)
{
	char name[0x80];
	sprintf(name, "%s.brsar", path);
	if (mDvdSoundArchive.Open(name)) {
		u32 size               = mDvdSoundArchive.GetHeaderSize();
		void* data             = MEMAllocFromExpHeapEx(gWiiGameHeap, size, 0x20);
		mDvdSoundArchive.mData = data;
		return mDvdSoundArchive.LoadHeader(data, size);
	}
	return FALSE;
}

static BOOL InitSoundArchivePlayer(CSoundArchivePlayer* player, CSound* sound)
{
	player->mReady      = 1;
	u32 size            = player->GetRequiredMemSize(&sound->mDvdSoundArchive);
	player->mSetupData  = MEMAllocFromExpHeapEx(gWiiGameHeap, size, 4);
	u32 size2           = player->GetRequiredStrmBufferSize(&sound->mDvdSoundArchive);
	player->mSetupData2 = MEMAllocFromExpHeapEx(gWiiGameHeap, size2, 0x20);
	return player->Setup(&sound->mDvdSoundArchive, player->mSetupData, size, player->mSetupData2, size2);
}

static BOOL InitSoundHeap(void* heap, u32 size)
{
	void* data = MEMAllocFromExpHeapEx(gWiiGameHeap, size, 0x20);
	return ((nw4r::snd::SoundHeap*)heap)->Create(data, size);
}

void* SoundHeapAlloc(void** slot, u32 size)
{
	*slot = MEMAllocFromExpHeapEx(gWiiGameHeap, size, 4);
	return *slot;
}

void SoundHeapFree(void** slot)
{
	MEMFreeToExpHeap(gWiiGameHeap, *slot);
	*slot = NULL;
}

extern "C" void InitAudio(CSound* sound, u32 heapSize)
{
	AIInit(NULL);
	AXInit();
	nw4r::snd::SoundSystem::InitSoundSystem(4, 3);
	sound->mSound3DManager.Init(sound, &sound->mArchivePlayer);
	sLoaderStack          = (u8*)MEMAllocFromExpHeapEx(gWiiGameHeap, 0x1000, 0x20);
	sound->mSoundHeapSize = heapSize;
	sound->mLoadPending   = FALSE;
}

extern "C" void ShutdownAudio(CSound* sound)
{
	nw4r::snd::SoundSystem::ShutdownSoundSystem();
	AXQuit();
	AIStopDMA();
}

BOOL CSound::OpenArchive(const char* path, s32 initialGroup)
{
	if (path != NULL) {
		if (OpenArchiveFile(path) == 0) {
			return TRUE;
		}
		if (InitSoundArchivePlayer(&mArchivePlayer, this) == 0) {
			return TRUE;
		}
		if (InitSoundHeap(&mSoundHeap, mSoundHeapSize) == 0) {
			return TRUE;
		}
	}
	if ((u32)initialGroup != (u32)-1) {
		return LoadGroup(initialGroup);
	}
	return TRUE;
}

BOOL CSound::OpenArchiveAsync(const char* path, s32 initialGroup)
{
	sLoaderArgs.mOwner = this;
	sLoaderArgs.mArg1  = (u32)path;
	sLoaderArgs.mArg2  = initialGroup;
	// written out, not Start: retail's code here is not Start's expansion, which LoadGroupAsync has
	sLoader.mStack     = sLoaderStack;
	sLoader.mStackSize = 0x1000;
	OSCreateThread(&sLoader, OpenArchiveThreadProc, &sLoaderArgs, sLoader.mStack + sLoader.mStackSize, sLoader.mStackSize, 0x10, 1);
	OSResumeThread(&sLoader);
	mLoadPending = TRUE;
	return TRUE;
}

BOOL CSound::LoadGroup(s32 groupId)
{
	if (mArchivePlayer.LoadGroup((u32)groupId, &mSoundHeap, 0)) {
		for (u32 i = 0; i < mDvdSoundArchive.GetPlayerCount(); i++) {
			if (mArchivePlayer.GetSoundPlayer(i).GetPlayableSoundCount() < 0x40) {
				mArchivePlayer.GetSoundPlayer(i).SetPlayableSoundCount(0x40);
			}
		}
		return TRUE;
	}
	return TRUE;
}

BOOL CSound::LoadGroupAsync(s32 groupId)
{
	sLoaderArgs.mOwner = this;
	sLoaderArgs.mArg1  = groupId;
	sLoader.Start(LoadGroupThreadProc, &sLoaderArgs, sLoaderStack, 0x1000);
	mLoadPending = TRUE;
	return TRUE;
}

void CSound::RestoreHeapLevel(s32 level)
{
	mSoundHeap.LoadState(level);
}

// NONMATCHING: retail keeps the slot counter in r31 and the slot walker in r30,
// this build swaps the two.
extern "C" void UpdateCSound(CSound* sound, u32 step)
{
	if (sound->mLoadPending && OSIsThreadTerminated(&sLoader)) {
		sound->mLoadPending = FALSE;
		sound->mSoundHeap.SaveState();
	}
	for (int i = 0; i < 0x40; i++) {
		if (sound->mArchivePlayer.mTracks.mHandles[i].IsAttachedSound()) {
			sound->mArchivePlayer.mTracks.mHandles[i].UpdateVolume(step);
			sound->mArchivePlayer.mTracks.mHandles[i].UpdatePitch(step);
		}
	}
	sound->mArchivePlayer.Update();
}

void WiiSound3D::Init(CSound* owner, void* player)
{
	mOwner  = owner;
	mPlayer = player;
}

// NONMATCHING: retail recomputes the listener list's address for the insert after the pointer
// assertion; this build keeps it in a register
void CSound3D::Init()
{
	u32 size   = mManager.GetRequiredMemSize(mArchive);
	void* data = MEMAllocFromExpHeapEx(gWiiGameHeap, size, 0x20);
	mManager.Setup(mArchive, data, size);
	mManager.SetMaxPriorityReduction(0x20);
	mManager.GetListenerList().PushBack(&mListener);
	mListener.SetInteriorSize(1.0f);
	mListener.SetMaxVolumeDistance(1.0f);
	mListener.SetUnitDistance(1.0f);
}

void CSound3D::SetListener(f32 angle, const Vec* pos)
{
	nw4r::math::MTX34 mtx;
	Vec up;
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	nw4r::math::VEC3 look(pos->x + (f32)sin(angle), pos->y, pos->z + (f32)cos(angle));
	C_MTXLookAt(mtx, pos, &up, look);
	mListener.SetMatrix(mtx);
}

void CSound3D::SetVolumePanPitch(f32 volume, f32 pan, f32 pitch)
{
	mListener.SetInteriorSize(volume);
	mListener.SetMaxVolumeDistance(pan);
	mListener.SetUnitDistance(pitch);
}
