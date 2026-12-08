// Retail xobj_ut.cpp (.text 0x800BD6B4-0x800C659C): object pools, member/subclass
// ctors and dtors, stage spawn, reader threads, and XAction base.
#include "game/wii/xobjflags.h" // first: its AnimSfx needs the real nw4r::math, ahead of xobj.h's shim
#include "game/wii/xobj.h"
#include "game/wii/xobjchr.h"
#include "game/wii/xobjfree.h"
#include "game/wii/xobjleticker.h"

// builds the 23 pools from heap arrays and starts the two reader threads
extern "C" void InitializeObjectPools(XOBJS* list)
{
#define XOBJ_POOL(slot, type, count, name)   \
	{                                        \
		type* objs     = new type[count];    \
		XObjPool& pool = list->mPools[slot]; \
		pool.mObjects  = (u8*)objs;          \
		pool.mUsed     = 0;                  \
		pool.mCount    = count;              \
		pool.mName     = name;               \
		pool.mStride   = sizeof(type);       \
		for (s32 i = 0; i < count; i++) {    \
			pool.Get(i)->InitializeObject(); \
		}                                    \
	}

	XOBJ_POOL(0, XObjScnCam, 1, "SCNCAM");
	XOBJ_POOL(1, XObjLight, 1, "LIGHT");
	XOBJ_POOL(3, XObjMap, 1, "MAP");
	XOBJ_POOL(2, XObjChr, 1, "CHR");
	XOBJ_POOL(4, XObj, 2, "ACTOR2");
	XOBJ_POOL(5, XObjActor3, 48, "ACTOR3");
	XOBJ_POOL(6, XObjSound, 8, "SOUND");
	XOBJ_POOL(7, XObjCoin, 96, "COIN");
	XOBJ_POOL(8, XObjItem, 64, "ITEM");
	XOBJ_POOL(9, XObjLeticker, 12, "LETICKER");
	XOBJ_POOL(10, XObjActorToy, 15, "ACTOR_TOY");
	XOBJ_POOL(11, XObjActorJenny, 1, "ACTOR_JENNY");
	XOBJ_POOL(12, XObjActorMama, 1, "ACTOR_MAMA");
	XOBJ_POOL(13, XObjActorPapa, 1, "ACTOR_PAPA");
	XOBJ_POOL(14, XObjActorTao, 1, "ACTOR_TAO");
	XOBJ_POOL(15, XObjActorDeca, 2, "ACTOR_DECA");
	XOBJ_POOL(16, XObjArmy, 21, "ARMY");
	XOBJ_POOL(17, XObjSpider, 16, "SPIDER");
	XOBJ_POOL(18, XObjSpiderSmall, 16, "SPIDER_SMALL");
	XOBJ_POOL(19, XObjSpiderBoss, 1, "SPIDER_BOSS");
	XOBJ_POOL(20, XObjDust, 64, "DUST");
	XOBJ_POOL(21, XObjHBox, 16, "HBOX");
	XOBJ_POOL(22, XObjFree, 400, "FREE");
#undef XOBJ_POOL

	list->mLoadState = 0;

	gAllObjectsReader.Create(ReadObjectListThread, NULL, 0x2000, 17, 1);
	gSingleObjectReader.Create(ReadSingleObjectThread, NULL, 0x2000, 16, 1);
}

// the light object's own state is only its CLight array; everything before it
// is the inlined XObj construction
XObjLight::XObjLight()
{
}

XObjLight::~XObjLight()
{
}

XObjMap::XObjMap()
{
}

// 0x800BEB4C-0x800C0EF0: XObjMapListA/B, ~XObjMap, XObjChr ctor and member ctors
#include "game/wii/xact.h"
#include "game/wii/xobjcamera.h"
#include "game/wii/xobjattachment.h"
#include "game/wii/cgame.h"

// retail .text 0x800BEB4C-0x800C0EF0:
// the XObjMapList record types, XObjMap's dtor, XObjChr's ctor and the run of
// member-class ctor/deleting-dtor weak emissions those ctors reference

XObjMapListA::XObjMapListA()
    : mItems(NULL)
    , mUsed(0)
    , mCap(0)
{
}

// NONMATCHING: retail keeps three dead beq's to the delete-skip on the this==0
// flags after the null-return (B has two); the member shape that emits them is
// not recovered. mUsed clears as a self-subtract in retail
XObjMapListA::~XObjMapListA()
{
	if (mItems != NULL) {
		mUsed -= mUsed;
		delete mItems;
	}
}

XObjMapListB::XObjMapListB()
{
}

XObjMapListB::~XObjMapListB()
{
}

// the two record arrays unwind through __destroy_arr, list B first
XObjMap::~XObjMap()
{
}

// retail 0x800BECE8: the player aggregate. It calls the XObjChrBase ctor out of
// line, stores its two vtables and runs the member chain in declaration order
// NONMATCHING: the same code; the vtable it stores still differs from retail's
// (0x80305DA0): XObjChrBase's callbacks and both classes' _28C/_290 are free functions
XObjChr::XObjChr()
{
}

// the member classes XObjChr's constructor builds out of line: the action kinds
// (wii/xact.h, wii/cgame.h) get one weak copy each here, the deleting destructors
// ride along with the vtables. The CStatus32 copy at 0x800BF148 stays missing: its
// retail callers inline it, so an out-of-line declaration would break them
XActLift::XActLift()
{
}

XActLift::~XActLift()
{
}

XActHang::XActHang()
{
}

XActHang::~XActHang()
{
}

XActJump::XActJump()
{
}

XActJump::~XActJump()
{
}

XActLadder::XActLadder()
{
}

XActLadder::~XActLadder()
{
}

XActRope::XActRope()
{
}

XActRope::~XActRope()
{
}

XActPush::XActPush()
{
}

XActPush::~XActPush()
{
}

XActTumble::XActTumble()
{
}

XActTumble::~XActTumble()
{
}

XActCopter::XActCopter()
{
}

XActCopter::~XActCopter()
{
}

XActPopper::XActPopper()
{
}

// destroys the ten shots and the two charge sound actors through __destroy_arr,
// which pulls each element class's deleting destructor into this unit
XActPopper::~XActPopper()
{
}

// one of an object's sound sources; the popper's charge builds its array out of line
AnimSfxActor::AnimSfxActor()
    : mActor(NULL)
{
}

AnimSfxActor::~AnimSfxActor()
{
}

// the radar action's members build out of line here: XObjChr's ctor calls it last,
// the two CScrnColor of mBeam come along as __construct_array's element ctor
XActRadar::XActRadar()
{
}

XActRadar::~XActRadar()
{
}

// the player state keeps two of these camera aim records (mEyeAimRecord/mHeadAimRecord
// in cgame.h); the ctor fills the CVec/TVec members' vtables, the dtor rides along
XObjScnCamInitRec::XObjScnCamInitRec()
{
}

XObjScnCamInitRec::~XObjScnCamInitRec()
{
}

// retail 0x800BFA08 on: the XObjChr aggregate's member ctors in address order.
// The bodies stay empty: retail's ctors are pure member-expansions -- the
// XObj/CObj base chain, the member vtables and the cord node array the
// compiler builds with __construct_array.

Params::Params()
{
}

Params::~Params()
{
}

XObjPlug::XObjPlug()
{
}

XObjPlugCordNode::XObjPlugCordNode()
{
}

XObjPlugCordNode::~XObjPlugCordNode()
{
}

// the deleting dtors of the classes above emit weak: each ctor's extab unwind
// table references them for partial-construction cleanup, so this TU pulls a
// weak copy like retail's (defining them out of line steals the vtable home
// and the @4@ thunks in xobjattachment/xobjplug)
XObjCopter::XObjCopter()
{
}

XObjPopper::XObjPopper()
{
}

XObjRadar::XObjRadar()
{
}

XObjOX::XObjOX()
{
}

// retail 0x800C0E98, last emission of this block: XObjChr's mPad member builds it
// (CPadOne base, the motion reset fields), its deleting dtor follows at 0x800C0F30
XPad::XPad()
{
}

// 0x800C0EF0-0x800C13B0: pad and player-menu ctors/dtors
#include "game/wii/cpad.h"
#include "game/wii/xpad.h"
#include "game/wii/xchrmenu.h"
#include "game/wii/ringmenu.h"
#include "game/wii/octamenu.h"

CPadOne::~CPadOne()
{
}

XPad::~XPad()
{
}

XObjChrMenu::XObjChrMenu()
{
}

OctaMenu::~OctaMenu()
{
}

AtcMenu::~AtcMenu()
{
}

DrsMenu::~DrsMenu()
{
}

XObjChrMenu::~XObjChrMenu()
{
}

OXMenu::OXMenu()
{
	mChr = NULL;
}

OXMenuMark::OXMenuMark()
{
}

OXMenuMark::~OXMenuMark()
{
}

OXMenu::~OXMenu()
{
}

// 0x800C13B0-0x800C5424: pool-subclass ctors and dtors

// the Wii pool subclasses' constructors and destructors, emitted together in
// retail .text 0x800C13B0-0x800C5424; this block is the Wii counterpart of the
// GameCube xobjctor.cpp that carried the same functions

// NONMATCHING: the ctor bodies' interior member initialization is only partly
// recovered; the ctors below emit the XObj prologue plus the member ctors the
// declarations provide, the rest of retail's field setup is not modeled yet

XObjChr::CPtclSet::CPtclSet()
{
}

XObjChr::CPtclSet::~CPtclSet()
{
}

// NONMATCHING: retail unwinds ~17 member lists (OXMenu, XObjChrMenu, XPad,
// Params and the anonymous records at _9CC.._D50 and _95D4.._1CB44); only the
// CPtclSet, CTexObj[2] and AnimSfxActor members are declared so far
XObjChr::~XObjChr()
{
}

XObjActor3::XObjActor3()
{
}

XObjActor3::CPtclSet::~CPtclSet()
{
}

XObjActor3::~XObjActor3()
{
}

// CJArchive's ctor expands inline here, as in retail (__vt__5CFile stores, -1 at _93C, 1 at _960)
XObjSound::XObjSound()
{
}

XObjSound::~XObjSound()
{
}

XObjFlags::~XObjFlags()
{
}

XObjCoin::XObjCoin()
{
	mFlags = &gCoinEventFlags;
}

XObjCoin::~XObjCoin()
{
}

XObjItem::XObjItem()
{
	mFlags = &gItemEventFlags;
}

XObjItem::~XObjItem()
{
}

// NONMATCHING: retail calls every member ctor out of line (__ct__9XObjActorFv
// for the base, __ct__9CStatus32Fv twice, __ct__4XObjFv for mFirst/mSecond,
// __ct__4CVecFv); our member layout is recovered (CStatus32@_D78, XObj@_D88 and
// _1730, CVec@_20DC, CStatus32@_21E4) but MWCC inlines all of it here. Moving
// XObj's ctor out of line flips the member calls to retail's form but then it
// also calls __ct__4XObjFv for the base subobject, which retail always expands
// inline -- IPA-boundary wall, same class as the dead vptr store
XObjActorToy::XObjActorToy()
{
}

// NONMATCHING: layout and member set are recovered (0xD78: CStatus32@0x9C0,
// CVec@0xAC4, CObjVec@0xAF0, AnimSfx@0xB20, AnimSfxActor[2]@0xB7C,
// XObjJointPart[8]@0xBAC), and XObj's, CJArchive's and CObjVec's ctors expand
// inline as in retail. Left: retail stores __vt__4XObj while the base is built,
// which ours drops; it saves from r23 where ours saves from r17; and it calls
// __construct_array twice where ours calls it once and builds mParts in its own
// bdnz loop.
XObjActor::XObjActor()
{
}

XObjActor::~XObjActor()
{
}

XObjActorToy::~XObjActorToy()
{
}

XObjActorJenny::XObjActorJenny()
{
}

XObjActorMama::XObjActorMama()
{
}

XObjActorPapa::XObjActorPapa()
{
}

XObjActorTao::XObjActorTao()
{
}

XObjActorDeca::XObjActorDeca()
{
}

// NONMATCHING: retail has out-of-line deleting dtors for the spiders at
// 0x800C3CB4/0x800C3FAC/0x800C429C in this block, but the classes declare their
// dtors inline so the spider units keep emitting their vtables and thunks; an
// out-of-line decl here pulls the vtables out of xobjspider*.cpp
XObjSpider::XObjSpider()
{
}

XObjSpiderSmall::XObjSpiderSmall()
{
}

XObjSpiderBoss::XObjSpiderBoss()
{
}

XObjDust::XObjDust()
{
	mFlags = &gDustEventFlags;
}

XObjDust::~XObjDust()
{
}

XObjHBox::XObjHBox()
{
}

XObjHBox::~XObjHBox()
{
}

XObjScnCam::XObjScnCam()
{
}

XObjScnCam::~XObjScnCam()
{
}

XObjLeticker::XObjLeticker()
{
}

XObjLeticker::~XObjLeticker()
{
}

XObjArmy::XObjArmy()
{
}

XObjArmySlot::XObjArmySlot()
{
}

XObjArmySlot::~XObjArmySlot()
{
}

XObjArmy::~XObjArmy()
{
}

XObjFree::XObjFree()
{
}

XObjFree::~XObjFree()
{
}

// 0x800C5424-0x800C6584: pool walks, stage spawn, reader threads, and XAction base
#include "game/wii/xobjs.h"
#include "game/wii/cthread.h"
#include "revolution/mem.h"
#include "Dolphin/os.h"

// the expanded heap mm::InitMem1 creates over the MEM1 arena; the draw lists'
// ref tables come out of it
extern MEMiHeapHead* gWiiMem1Heap;

// first object whose status flags match value under mask, -1 without one
inline s32 XObjPool::Find(u64 mask, u64 value) const
{
	for (s32 i = 0; i < mCount; i++) {
		if ((Get(i)->mStatus.mFlags & mask) == value) {
			return i;
		}
	}
	return -1;
}

// ResetForNewGame on every object of the 23 pools
extern "C" void ResetPooledObjects(XObjPool* pools)
{
	for (s32 index = 0; index < 23; ++index) {
		XObjPool& pool = pools[index];
		for (s32 i = 0; i < pool.mCount; ++i) {
			pool.Get(i)->ResetForNewGame();
		}
	}
}

// queues the stage read while idle, then steps through the list's states; true when done
extern "C" s32 UpdateStageObjectLoading(XOBJS* list)
{
	if (list->mLoadState == 0) {
		gAllObjectsReader.QueueRead((void*)1, list);
		list->mLoadState = 1;
	}
	if (list->mLoadState == 2) {
		list->mLoadState = 3;
	}
	if (list->mLoadState == 3) {
		list->mLoadState = 0;
	}
	return list->mLoadState == 0;
}

// grabs an object from its pool for every stage entry, then reads them in order
void XOBJS::ReadAll()
{
	for (s32 i = 0; i < (s32)ARRAY_SIZE(mPools); i++) {
		mPools[i].mUsed = 0;
	}

	gGame.ClearStatusFlags(0x2000000000ULL);
	gGame.ClearStatusFlags(0x100000000000ULL);

	s32 i;
	for (i = 0; GetStagePlacementByIndex(i)->mObjectId >= 0; i++) { // the placement list ends at id -1
		CoordInfo info(GetStagePlacementByIndex(i));
		if (mObjects[i] == NULL) {
			s32 category = GetObjData(&info)->mCategory;
			if (gGame.GetStatusFlags(0x2000000000ULL) == 0 && (info.mPlacement->mFlags & 0x2000)) {
				gGame.SetStatusFlags(0x2000000000ULL);
			}
			if (gGame.GetStatusFlags(0x100000000000ULL) == 0 && (info.mPlacement->mFlags & 0x4)) {
				gGame.SetStatusFlags(0x100000000000ULL);
			}
			if (mPools[category].mUsed >= mPools[category].mCount) {
				OSPanic("xobj_ut.cpp", 0xd1, "XOBJ_CLASS_%s:: cnt=%d, max=%d\n", mPools[category].mName, mPools[category].mUsed + 1,
				        mPools[category].mCount);
			}
			mObjects[i]              = mPools[category].Get(mPools[category].mUsed);
			mObjects[i]->mStageIndex = i;
			mObjects[i]->mPoolIndex  = mPools[category].mUsed;
			mPools[category].mUsed++;
		}
	}
	mObjectCount     = i;
	mLoadObjectIndex = 0;

	for (s32 i = 0; i < mObjectCount; i++) {
		StagePlacement* obj = GetStagePlacementByIndex(i);
		CoordInfo info(obj);
		if ((obj->mFlags & 0x80000000) == 0) { // 0x80000000 skips the placement load
			while (!mObjects[mLoadObjectIndex]->LoadFromPlacement(info)) { }
		}
		mLoadObjectIndex++;
		if (gGame.mResetRequested) {
			break;
		}
	}
	mLoadState = 2;
}

// releases every listed object; the first object of pool 3 (the map) goes last
extern "C" void ReleaseStageObjectList(XOBJS* list)
{
	for (s32 i = 0; i < list->mObjectCount; i++) {
		if (list->mObjects[i] != NULL && list->mObjects[i] != (XObj*)list->mPools[3].mObjects) {
			list->mObjects[i]->Release();
			list->mObjects[i] = NULL;
		}
	}
	for (s32 i = 0; i < list->mObjectCount; i++) {
		if (list->mObjects[i] != NULL && list->mObjects[i] == (XObj*)list->mPools[3].mObjects) {
			list->mObjects[i]->Release();
			list->mObjects[i] = NULL;
		}
	}
	list->mObjectCount     = 0;
	list->mLoadObjectIndex = 0;
}

// puts one read on the queue; QueueRead of the base and XObjReadOne and
// SpawnObjectFromPlacement all expand this body, so they share its panic line. It is
// an ordinary function: retail keeps its panic text in the file's string pool
BOOL XObjRead::ReadStart(void* obj, void* info)
{
	for (s32 i = 0; i < 8; i++) {
		if (mReqs[i].mObj == NULL) {
			mReqs[i].mObj  = obj;
			mReqs[i].mInfo = info;
			OSSendMessage(&mQueue, &mReqs[i], OS_MESSAGE_BLOCK);
			return TRUE;
		}
	}
	OSPanic("xobj_ut.cpp", 0x1d0, "no more space for XObjRead thread!\n");
	return FALSE;
}

// hands a free pool object to a stage placement; direct takes the next used slot, the
// other way finds an unused one first. async queues the read on the single-object thread. Only the Wii has the
// direct path and the stage index
// NONMATCHING: retail reloads the new slot from the object table for each store (0x800C59A0, 0x800C59B8), as GameCube
// retail does (0x801327B0); in the inlined QueueRead retail sets up the loop count and stores the flag one slot earlier
extern "C" XObj* SpawnObjectFromPlacement(XOBJS* list, CoordInfo* info, s32 direct, BOOL async)
{
	XObj* obj;
	AttrInfo attr(info);
	s16 category   = attr.mObjData ? attr.mObjData->mCategory : 0;
	XObjPool& pool = list->mPools[category];

	if (direct) {
		obj = pool.Get(pool.mUsed);
		if (obj != NULL) {
			list->mObjects[list->mObjectCount] = obj;
			obj->mStageIndex                   = list->mObjectCount;
			obj->mPoolIndex                    = pool.mUsed++;
			++list->mObjectCount;
			if (async) {
				if (!gSingleObjectReader.QueueRead(obj, info->mPlacement)) {
					obj = NULL;
				}
			} else {
				while (!obj->LoadFromPlacement(*info)) { }
				gGame.SetStatusFlags(0x1000);
			}
		}
	} else {
		s32 index = pool.Find(0x4040000000000001ULL, 0);
		if (index >= 0) {
			obj = pool.Get(index);
			if (index >= pool.mUsed) {
				// a slot past the used range joins the stage's object list
				list->mObjects[list->mObjectCount] = obj;
				obj->mStageIndex                   = list->mObjectCount;
				obj->mPoolIndex                    = pool.mUsed++;
				++list->mObjectCount;
			}
			if (async) {
				if (!gSingleObjectReader.QueueRead(obj, info->mPlacement)) {
					obj = NULL;
				}
			} else {
				while (!obj->LoadFromPlacement(*info)) { }
				gGame.SetStatusFlags(0x1000);
			}
		} else {
			obj = NULL;
		}
	}
	return obj;
}

// the object's slot in the stage's object table, -1 when it is not listed
extern "C" s32 FindStageObjectIndex(XOBJS* list, XObj* obj)
{
	for (s32 i = 0; i < list->mObjectCount; i++) {
		if (list->mObjects[i] == obj) {
			return i;
		}
	}
	return -1;
}

// allocates the list's ref table off the MEM1 heap: 1024 slots, every one free
// at boot; the GameCube kept the table inside the list itself
void XObjDrawList::Initialize()
{
	mRefs = (WiiObjectRef*)MEMAllocFromExpHeapEx(gWiiMem1Heap, 0x2000, 4);
	for (s32 i = 0; i < 1024; i++) {
		mRefs[i].mObj = NULL;
	}
	mCount = 0;
}

// starts the queue, clears the request slots, makes the stack and runs the thread
BOOL XObjRead::Create(OSThreadStartFunction func, void* param, u32 stackSize, OSPriority priority, u16 attr)
{
	mQueue.Initialize(8);
	for (s32 i = 0; i < 8; i++) {
		mReqs[i].mObj = NULL;
	}
	mStack     = (u8*)MEMAllocFromExpHeapEx(gWiiGameHeap, stackSize, 4);
	mStackSize = stackSize;
	if (OSCreateThread(this, func, param, mStack + stackSize, stackSize, priority, attr)) {
		mStackSize = stackSize;
	}
	OSResumeThread(this);
	return FALSE;
}

// allocates the message buffer and inits the queue
void CMsgQueue::Initialize(s32 count)
{
	mMsgs = (OSMessage*)MEMAllocFromExpHeapEx(gWiiGameHeap, count * 4, 4);
	OSInitMessageQueue(this, mMsgs, count);
}

// the request slots, then the queue
BOOL XObjRead::QueueRead(void* object, void* info)
{
	return ReadStart(object, info);
}

// waits for a request and lets the object handle it
void XObjRead::RunRequestLoop()
{
	void* msg;
	for (;;) {
		OSReceiveMessage(&mQueue, &msg, OS_MESSAGE_BLOCK);
		ProcessRequest((XObjReadReq*)msg);
	}
}

void XObjRead::ProcessRequest(XObjReadReq* req)
{
}

// the all-objects thread body
extern "C" void* ReadObjectListThread(void* arg)
{
	gAllObjectsReader.RunRequestLoop();
	return NULL;
}

// the queued list fills the stage
void XObjReadAll::ProcessRequest(XObjReadReq* req)
{
	((XOBJS*)req->mInfo)->ReadAll();
	req->mObj = NULL;
}

// the single-object thread body
extern "C" void* ReadSingleObjectThread(void* arg)
{
	gSingleObjectReader.RunRequestLoop();
	return NULL;
}

// a placement read joins the queue
BOOL XObjReadOne::QueueRead(void* object, void* info)
{
	static_cast<XObj*>(object)->mStatus.mFlags |= 0x0040000000000000ULL; // a placement read is queued
	return ReadStart(object, info);
}

// loads the queued object on this thread until the placement says it is done
void XObjReadOne::ProcessRequest(XObjReadReq* req)
{
	XObj* obj = static_cast<XObj*>(req->mObj);
	CoordInfo info(static_cast<StagePlacement*>(req->mInfo));
	while (!obj->LoadFromPlacement(info)) {
		OSYieldThread();
	}
	req->mObj = NULL;
	obj->mStatus.mFlags &= ~0x0040000000000000ULL;
}

// true while a request waits in either reader
extern "C" BOOL HasPendingObjectReads()
{
	return gAllObjectsReader.HasPendingReads() || gSingleObjectReader.HasPendingReads();
}

// true while one of the eight slots holds a request
BOOL XObjRead::HasPendingReads()
{
	for (s32 i = 0; i < 8; i++) {
		if (mReqs[i].mObj != NULL) {
			return TRUE;
		}
	}
	return FALSE;
}

// the placement's flag index
s32 XObjFlags::GetFlagIndex()
{
	return mPlacementParam1;
}

// clears every flag the object's placements ever set
void XObjFlags::ResetForNewGame()
{
	u32* flags = mFlags->mFlags;
	for (u32 i = 0; i < ARRAY_SIZE(mFlags->mFlags); ++i) {
		flags[i] = 0;
	}
}

XObjReadAll gAllObjectsReader;
XObjReadOne gSingleObjectReader;

void XAction::Reset()
{
	mState         = 0;
	mMoveDirection = 0;
	mTarget        = NULL;
	mTargetState   = 0;
}

void XAction::Init(XObjChr* owner)
{
	mOwner = owner;
	Reset();
}

XObjReadAll::~XObjReadAll()
{
}

XObjReadOne::~XObjReadOne()
{
}
