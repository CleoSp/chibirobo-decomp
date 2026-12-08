#ifndef GAME_WII_XOBJ_H
#define GAME_WII_XOBJ_H

// the empty destructors stay in the classes: Wii retail emits them as weak copies outside the classes' own files

#include "types.h"
#include <stdlib.h>
#include <vector>

// brings in nw4r/math/math_types.h via nw4r/snd/snd_Sound3DManager.h
#include "game/wii/animsfx.h"

#include "revolution/gx.h"
#include "revolution/mtx.h"

#include "game/wii/cptcl.h"
#include "game/wii/ctpl.h"
#include "game/wii/cfile.h"
#include "game/wii/coordinfo.h"
#include "game/wii/cstatus64.h"
#include "game/wii/ctrigon.h"
#include "game/wii/mapfloorhit.h"
#include "game/wii/evt.h"
#include "game/wii/ut.h"
#include "game/wii/xobjdata.h"
#include "game/wii/cmsgqueue.h"
#include "game/wii/cgs.h"
#include "game/wii/cresfile.h"
#include "game/wii/xobjs.h"
#include "game/wii/xobjcamera.h"
#include "game/wii/xpad.h"
#include "game/wii/xchrmenu.h"
#include "revolution/mem.h"
#include "nw4r/db/db_assert.h"

struct EffectInstance;

extern "C" {
#include "Dolphin/OS/OSMessage.h"
#include "Dolphin/OS/OSThread.h"
}
#include "game/wii/cthread.h"

// one of an object's floors, a list of them ends at an id of -1; the GameCube struct with the ground type split in two
struct XObjFloor {
	s16 mId;              // _00
	u8 mMaterial;         // _02, ground types 13 and up count as none
	u8 mFlags;            // _03, bit 0 includes this floor in contact tests, bit 1 in screen bounds
	s32 mCenterOffset[3]; // _04, in hundredths
	s32 mYawDegrees;      // _10
	s32 mExtent[3];       // _14, in hundredths
};
STATIC_ASSERT(sizeof(XObjFloor) == 0x20);

// the Wii XObj family, as far as xobj_ut.cpp's pool setup verifies it: names and
// sizes come from the retail RTTI strings and the element strides the pool
// constructors pass to __construct_new_array.
//
// XObj's vtable (retail __vt__4XObj at 0x80302438) has two parts, so XObj's
// chain carries two polymorphic bases: RTTI names them nw4r::g3d::
// ICalcWorldCallback at object _00 (4 slots) and nw4r::g3d::IScnObjCallback at
// object _04 (the destructor and five callbacks, the part's header at +_18; the
// three CObj does not override are weak empty bodies at 0x80031E18-0x80031E20).
// MWCC appends a class's own virtuals behind the last part and reaches them
// through the first part's pointer, so the slot comments of CObj and XObj below
// count from the start of the whole table: CObj's own run from _38 to _148 (the
// last two are its overriders of IScnObjCallback's, which the second part
// reaches through this-adjusting thunks), XObj's from
// _14C (verified against InitializeObjectPools' virtual calls and against the
// calls inside the two classes' small virtuals at 0x800433FC-0x80044500).
#include "nw4r/g3d.h"

#include "game/wii/xobjjointdata.h"

class CCamera;

#include "game/wii/cobjvec.h"

// small polymorphic members the aggregate constructors only tag with a vtable;
// their names come from the retail RTTI strings, their members are not yet
// recovered
class CResource {
public:
	virtual ~CResource() { }
};

// the game's wrapper around an nw4r scene model, base of NW_Anm (RTTI). its
// vtable sits behind the members, at _58: CObj keeps one at _E8 with the vtable
// at _140, CJArchive an NW_Anm with the vtable at _58, and both constructors
// clear the two leading words. member names are the ones the unit's nw4r
// pointer checks print ("m_pScnMdl", "m_resources.scn")
// the cross-fade of NW_Obj's skeletal animations: nw4r's blend object with four children, the
// newest at 0, and per child the anim's name and the weight it gains or loses a frame. the
// member name is the one its pointer check prints ("m_pBlend"); the class name is not known
class NW_ChrBlend {
public:
	void Init(MEMAllocator* allocator, u32* size, nw4r::g3d::ResMdl mdl);  // 0x802B8E7C
	void Attach(nw4r::g3d::AnmObjChrRes* chr, f32 blend, f32 blendFrames); // 0x802B8FD4
	void SetUpdateRate(nw4r::g3d::AnmObj* obj, f32 rate);                  // 0x802B9238
	void Update(f32 frames);                                               // 0x802B9364
	void DetachAll();                                                      // 0x802B94F8

	nw4r::g3d::AnmObjChrBlend* m_pBlend; // _00
	const char* mNames[4];               // _04
	f32 mWeightSteps[4];                 // _14
};
STATIC_ASSERT(sizeof(NW_ChrBlend) == 0x24);

// the game's wrapper around an nw4r scene model, base of NW_Anm (RTTI). its
// vtable sits behind the members, at _58: CObj keeps one at _E8 with the vtable
// at _140, CJArchive an NW_Anm with the vtable at _58, and both constructors
// clear the two leading words. member names are the ones the unit's nw4r
// pointer checks print ("m_pScnMdl", "m_resources.chr" and the rest)
class NW_Obj {
public:
	NW_Obj() { }

	void CreateScnMdl(int numView, BOOL blend, BOOL noTevColor, const char* name);             // 0x802B6560
	CVec GetNodeRotate(nw4r::g3d::ResNode node) const;                                         // 0x80043518, in radians
	CVec GetNodeTranslate(nw4r::g3d::ResNode node) const;                                      // 0x80043988
	void Release(BOOL freeResource);                                                           // 0x802B6690
	nw4r::g3d::AnmObjChrRes* GetAnmObjChrRes() const;                                          // 0x802B6850
	void SetAnim(const char* name, s32 id, f32 frame, f32 blend, f32 blendFrames);             // 0x802B68D8
	const char* SetAnmChr(const char* name, s32 id, f32 frame, f32 blend, f32 blendFrames);    // 0x802B698C
	void RemoveAnmChr();                                                                       // 0x802B6B00
	const char* SetAnmVis(const char* name, s32 id, f32 frame);                                // 0x802B6B84
	void RemoveAnmVis();                                                                       // 0x802B6CD8
	const char* SetAnmClr(const char* name, s32 id, f32 frame);                                // 0x802B6D50
	void RemoveAnmClr();                                                                       // 0x802B6EA4
	const char* SetAnmTexPat(const char* name, s32 id, f32 frame);                             // 0x802B6F1C
	void RemoveAnmTexPat();                                                                    // 0x802B7070
	const char* SetAnmTexSrt(const char* name, s32 id, f32 frame);                             // 0x802B70E8
	void RemoveAnmTexSrt();                                                                    // 0x802B723C
	const char* SetAnmShp(const char* name, s32 id, f32 frame);                                // 0x802B72B4
	void RemoveAnmShp();                                                                       // 0x802B7408
	BOOL SetResAnmChr(const nw4r::g3d::ResAnmChr& chr, f32 frame, f32 blend, f32 blendFrames); // 0x802B7480
	void CreateAnmChr(const nw4r::g3d::ResAnmChr& chr, f32 frame, f32 blend, f32 blendFrames); // 0x802B74EC
	BOOL SetResAnmVis(const nw4r::g3d::ResAnmVis& vis, f32 frame);                             // 0x802B77A4
	void CreateAnmVis(const nw4r::g3d::ResAnmVis& vis, f32 frame);                             // 0x802B7810
	BOOL SetResAnmClr(const nw4r::g3d::ResAnmClr& clr, f32 frame);                             // 0x802B79FC
	void CreateAnmClr(const nw4r::g3d::ResAnmClr& clr, f32 frame);                             // 0x802B7A68
	BOOL SetResAnmTexPat(const nw4r::g3d::ResAnmTexPat& pat, f32 frame);                       // 0x802B7C58
	void CreateAnmTexPat(const nw4r::g3d::ResAnmTexPat& pat, f32 frame);                       // 0x802B7D84
	BOOL SetResAnmTexSrt(const nw4r::g3d::ResAnmTexSrt& srt, f32 frame);                       // 0x802B7F74
	void CreateAnmTexSrt(const nw4r::g3d::ResAnmTexSrt& srt, f32 frame);                       // 0x802B7FE0
	BOOL SetResAnmShp(const nw4r::g3d::ResAnmShp& shp, f32 frame);                             // 0x802B81D0
	void CreateAnmShp(const nw4r::g3d::ResAnmShp& shp, f32 frame);                             // 0x802B823C
	void RemoveAnimAll();                                                                      // 0x802B842C
	void SetUpdateRate(f32 rate);                                                              // 0x802B8490
	void UpdateBlend(f32 frames);                                                              // 0x802B857C
	void RemoveAnmChrAll();                                                                    // 0x802B8594
	void SetAnmScn(u32 id, f32 frame);                                                         // 0x802B8600
	void ReleaseWork();                                                                        // 0x802B8674, frees the scene anim
	void CreateAnmScn(nw4r::g3d::ResAnmScn& scn, f32 frame);                                   // 0x802B86B8
	void InitColorTev();                                                                       // 0x802B886C
	void SetColors(GXColor add, GXColor mul);                                                  // 0x802B8C8C

	nw4r::g3d::ResFile m_resFile; // _00
	nw4r::g3d::ResMdl m_resMdl;   // _04
	nw4r::g3d::ScnMdl* m_pScnMdl; // _08, NULL without a model
	NW_ChrBlend m_blend;          // _0C
	u8 m_flags;                   // _30, 1: the skeletal anims cross-fade through m_blend
	struct {
		nw4r::g3d::AnmObjChrRes* chr;       // _34
		nw4r::g3d::AnmObjVisRes* vis;       // _38
		nw4r::g3d::AnmObjMatClrRes* matclr; // _3C
		nw4r::g3d::AnmObjTexPatRes* texpat; // _40
		nw4r::g3d::AnmObjTexSrtRes* texsrt; // _44
		nw4r::g3d::AnmObjShpRes* shp;       // _48
		nw4r::g3d::AnmScnRes* scn;          // _4C
	} m_resources;
	const char* mDefaultTexPat; // _50, the pattern anim played while no other is asked for
	const char* mTexPatName;    // _54, the pattern anim playing

	virtual ~NW_Obj() { } // _58
	// _0C, the base's own reading is "has a resource"; NW_Anm overrides it with its file's read state
	nw4r::g3d::ResFile GetResFile() { return m_resFile; }
	virtual BOOL IsLoaded() { return m_resFile.IsValid(); }
};
STATIC_ASSERT(sizeof(NW_Obj) == 0x5C);

class NW_Anm : public NW_Obj {
public:
	virtual ~NW_Anm() { }                                // _08
	virtual BOOL IsLoaded() { return mFile.IsLoaded(); } // _0C

	CFile mFile; // _5C, the archive read the extra animation file comes through
};
STATIC_ASSERT(sizeof(NW_Anm) == 0x148);

// anims waiting to play after the current one. unlike the GameCube layout the
// vtable leads the object on the Wii (retail stores __vt__9CAnmQueue at _7B8
// inside XObj); the queue members behind it are not yet recovered
class CAnmQueue {
public:
	virtual ~CAnmQueue() { }

	// the push anchor and the per-axis move limits the GameCube kept on XObj itself
	// (SetClampedPushPositionXZ at 0x800B61FC reads _7BC.._7D0, inside the queue)
	f32 mAnchorX;        // _04
	f32 mAnchorZ;        // _08
	f32 mLimitPosX;      // _0C
	f32 mLimitNegX;      // _10
	f32 mLimitPosZ;      // _14
	f32 mLimitNegZ;      // _18
	u32 mMarkerOverride; // _1C, ResetObjectState puts 0x80000000 here, the GameCube kept it on XObj

	// _20, XObj::SetColor writes them (verified at 0x800B67F8); the rest of the queue's
	// members are not yet recovered
	XObjColorStep mColorStep[2];
};
STATIC_ASSERT(sizeof(CAnmQueue) == 0x68);

// the Wii object archive, replacing the GameCube CJArchive/CJAnim pair: the
// retail ctor (0x800BE7E0) constructs an NW_Anm and the CFile the archive reads
// go through. XObj keeps one and XObjChr a second one
class CJArchive {
public:
	CJArchive() { }

	NW_Anm mAnm; // _00, its vtable at _58 and its CFile at _5C
};
STATIC_ASSERT(sizeof(CJArchive) == 0x148);

// element of XObjMap's two 100-entry record lists: 0xC bytes. The list-B
// ctor/dtor at 0x800BEBDC/0x800BEBF0 wrap the MSL vector of sort records.
class XObjMapListA {
	friend class XObjMap;

public:
	XObjMapListA();
	~XObjMapListA();

	u32* mItems; // _00
	s32 mUsed;   // _04
	s32 mCap;    // _08
};
STATIC_ASSERT(sizeof(XObjMapListA) == 0xC);

struct XObjMapSortRec {
	u32 mTri; // _00
	f32 mY;   // _04
};
STATIC_ASSERT(sizeof(XObjMapSortRec) == 8);

class XObjMapListB : public std::vector<XObjMapSortRec> {
	friend class XObjMap;

public:
	XObjMapListB();
	~XObjMapListB();
};
STATIC_ASSERT(sizeof(XObjMapListB) == 0xC);

// an animation as the objects ask for it: its index in the object's own file and the name it is
// looked up by in mAnmSource. the type's name is not known
struct CObjAnim {
	s32 mId;           // _00
	const char* mName; // _04
};

// the shared base of the game's scene objects: the two nw4r callback
// interfaces plus CObj's own members. the member list below is decoded from
// the stores in the retail aggregate constructors; the nine vec members come
// in three {TVec,CVec,CVec} groups matching the GameCube CObjVec shape, so
// they are named after the three move steppers the GameCube CXObj keeps in
// CObjVecs
class CObj : public nw4r::g3d::ICalcWorldCallback, public nw4r::g3d::IScnObjCallback {
public:
	// the retail aggregate constructors show all nine vecs zeroed while the
	// vec members' own ctors stay empty, so the zeros come from here
	CObj()
	{
		mMoveTranslate.Set(0.0f, 0.0f, 0.0f);
		mMoveTarget0.Set(0.0f, 0.0f, 0.0f);
		mMoveSpeed0.Set(0.0f, 0.0f, 0.0f);
		mMoveRotate.Set(0.0f, 0.0f, 0.0f);
		mMoveTarget1.Set(0.0f, 0.0f, 0.0f);
		mMoveSpeed1.Set(0.0f, 0.0f, 0.0f);
		mMoveScale.Set(0.0f, 0.0f, 0.0f);
		mMoveTarget2.Set(0.0f, 0.0f, 0.0f);
		mMoveSpeed2.Set(0.0f, 0.0f, 0.0f);
	}
	virtual ~CObj() { }
	virtual void ExecCallbackA(nw4r::g3d::ChrAnmResult* pResult, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj); // _0C
	virtual void ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj); // _10
	virtual void ExecCallbackC(nw4r::math::MTX34* pMtxArray, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj);     // _14
	virtual BOOL ReadAsync(ResourceFile* file, const char* path, u32 model, u32 flags, u32 offset, u32 size);                   // _38
	virtual BOOL ReadCheck();                                                                                                   // _3C
	virtual void Release();                                                                                                     // _40
	virtual BOOL StepTranslate(f32 frames);                                                                                     // _44
	virtual BOOL StepRotate(f32 frames);                                                                                        // _48
	virtual BOOL StepScale(f32 frames);                                                                                         // _4C
	virtual nw4r::g3d::ResNode GetResNode(const char* name);                                                                    // _50
	virtual nw4r::g3d::ResNode GetResNode(u32 index);                                                                           // _54
	virtual nw4r::g3d::ResNode GetResNode();     // _58, the first node
	virtual nw4r::g3d::ResNode GetRootResNode(); // _5C
	virtual void SetTranslateX(f32 x);           // _60
	virtual void SetTranslateY(f32 y);           // _64
	virtual void SetTranslateZ(f32 z);           // _68
	virtual void SetRotationX(f32 x);            // _6C
	virtual void SetRotationY(f32 y);            // _70
	virtual void SetRotationZ(f32 z);            // _74
	virtual void SetScaleX(f32 x);               // _78
	virtual void SetScaleY(f32 y);               // _7C
	virtual void SetScaleZ(f32 z);               // _80
	virtual void SetPos(f32 x, f32 y, f32 z);    // _84
	virtual void SetRot(f32 x, f32 y, f32 z);    // _88
	virtual void SetScale(f32 x, f32 y, f32 z)   // _8C
	{
		mMoveScale.x   = x;
		mMoveScale.y   = y;
		mMoveScale.z   = z;
		mMoveTarget2.x = x;
		mMoveTarget2.y = y;
		mMoveTarget2.z = z;
	}
	virtual void SetPos(const Vec& pos);     // _90
	virtual void SetRot(const Vec& rot);     // _94
	virtual void SetScale(const Vec& scale); // _98
	virtual void SetScale(f32 scale) { SetScale(scale, scale, scale); }
	virtual MtxP GetWorldMtx(nw4r::g3d::ResNode node);                                       // _A0, NULL without a model
	virtual MtxP GetWorldMtx(const char* name);                                              // _A4
	virtual MtxP GetWorldMtx(u32 index);                                                     // _A8
	virtual MtxP GetWorldMtx();                                                              // _AC
	virtual CVec GetWorldPos(nw4r::g3d::ResNode node);                                       // _B0
	virtual CVec GetWorldPos(const char* name);                                              // _B4
	virtual CVec GetWorldPos(u32 index);                                                     // _B8
	virtual CVec GetWorldPos();                                                              // _BC
	virtual CVec GetNodeTranslate(nw4r::g3d::ResNode node);                                  // _C0, the node's own translation
	virtual CVec GetNodeTranslate(const char* name);                                         // _C4
	virtual CVec GetNodeTranslate(u32 index);                                                // _C8
	virtual CVec GetNodeTranslate();                                                         // _CC
	virtual f32 GetNodeRotateX(nw4r::g3d::ResNode node);                                     // _D0, the node's own rotation, in radians
	virtual f32 GetNodeRotateX(const char* name);                                            // _D4
	virtual f32 GetNodeRotateX(u32 index);                                                   // _D8
	virtual f32 GetNodeRotateX();                                                            // _DC
	virtual f32 GetNodeRotateY(nw4r::g3d::ResNode node);                                     // _E0
	virtual f32 GetNodeRotateY(const char* name);                                            // _E4
	virtual f32 GetNodeRotateY(u32 index);                                                   // _E8
	virtual f32 GetNodeRotateY();                                                            // _EC
	virtual f32 GetNodeRotateZ(nw4r::g3d::ResNode node);                                     // _F0
	virtual f32 GetNodeRotateZ(const char* name);                                            // _F4
	virtual f32 GetNodeRotateZ(u32 index);                                                   // _F8
	virtual f32 GetNodeRotateZ();                                                            // _FC
	virtual void SetMoveDir(const Vec* dir, f32 speed);                                      // _100
	virtual void SetRotateY(f32 target, f32 speed);                                          // _104
	virtual void SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate); // _108
	virtual void SetAnim(const CObjAnim* anim, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate); // _10C
	virtual void ClearAnim();                                                                              // _110
	virtual void SetAnimRate(f32 rate);                                                                    // _114
	virtual void UpdateAnim(f32 speed);         // _118, the GameCube's UpdateAnim
	virtual s32 GetAnimId() { return mAnimId; } // _11C
	virtual f32 GetAnimRate(s32 index);         // _120
	virtual f32 GetAnimRate();                  // _124
	virtual f32 GetAnimFrame();                 // _128
	virtual f32 GetAnimEndFrame();              // _12C
	virtual bool IsAnimEnd(f32 frames);         // _130, the animation runs out within frames
	virtual bool IsAnimDone()
	{
		f32 frame = GetAnimFrame();
		return frame + mAnimRate[1] >= GetAnimEndFrame();
	}
	virtual void SetAnmScn(u32 id, f32 frame, f32 rate); // _138
	virtual void ReleaseModelWork();                     // _13C
	virtual bool IsAnmScnEnd();                          // _140, the scene animation has run out
	virtual void ExecCallback_CALC_WORLD(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param,
	                                     void* info); // _144, IScnObjCallback's
	// the IScnObjCallback override: overriding a second base's virtual adds a slot here
	virtual void ExecCallback_CALC_MAT(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param, void* info); // _148

	void Init();
	BOOL Load(ResourceFile* file, const char* path, u32 model, u32 flags, u32 offset, u32 size);
	void SetAnmSource(NW_Obj* source);                // 0x802B9B64
	void ClearAnmSource();                            // 0x802B9BEC
	void SetMatAnim(const CObjAnim* anim, f32 frame); // 0x802BA134
	void SetAnmScnRate(f32 rate);

	// the node's world matrix, NULL without a model. retail expands the same code in GetWorldMtx
	// (0x8001A3C0) and in GetWorldPos (0x80043B54), with the node copied first as an argument is
	MtxP GetNodeWorldMtx(nw4r::g3d::ResNode node) const
	{
		if (mObject.m_pScnMdl != NULL) {
			u32 mtxId = node.GetMtxID();
			return mObject.m_pScnMdl->GetWldMtxArray()[mtxId].m;
		}
		return NULL;
	}

	s32 mLoadState;        // _08, 1 while the resource file is being read
	u32 mModel;            // _0C
	u32 mLoadFlags;        // _10
	CFileRequest mRequest; // _14
	CResource mResource;   // _2C
	TVec mMoveTranslate;   // _30
	CVec mMoveTarget0;     // _40
	CVec mMoveSpeed0;      // _50
	TVec mMoveRotate;      // _60
	CVec mMoveTarget1;     // _70
	CVec mMoveSpeed1;      // _80
	TVec mMoveScale;       // _90
	CVec mMoveTarget2;     // _A0
	CVec mMoveSpeed2;      // _B0
	s32 mAnimId;           // _C0
	f32 mAnimRate[4];      // _C4, the animation's rate and the one last handed on, then the same for the scene anm
	CColor mColor0;        // _D4, the two colors the materials blend in
	CColor mColor1;        // _DC
	u8 mColorsChanged;     // _E4, set until the next material callback hands them to the model
	NW_Obj mObject;        // _E8
	NW_Obj* mAnmSource;    // _144, a second file the anims are looked up in by name first, or NULL
	u8 mAnimFromSource;    // _148, the playing anim came from mAnmSource
	u8 _149[7];
};
STATIC_ASSERT(sizeof(CObj) == 0x150);

// a queued anim
struct XObjAnimSlot {
	s32 mAnim; // _00, -1 when the slot is free
	s16 mA;    // _04
	s16 mB;    // _06
};
STATIC_ASSERT(sizeof(XObjAnimSlot) == 0x8);

class XObj : public CObj {
public:
	// retail's derived ctors expand this inline; a weak __ct__4XObjFv copy is
	// emitted wherever an out-of-line call survives (0x800BE5B0 in xobj_ut's range)
	XObj() { }
	// the trivial body: retail's aggregate destructors inline it to nothing, the
	// standalone __dt__4XObjFv at 0x8002D57C is the deleting variant
	virtual ~XObj() { }
	virtual void InitializeObject();                       // _14C, first of XObj's own virtuals; R24J01 0x800AC07C calls
	                                                       // zero-arg CObj::Init() at 0x802B95C0, dropping GC's u32 parameter
	virtual void ResetForNewGame();                        // _150
	virtual void ResetObjectState();                       // _154
	virtual BOOL LoadFromPlacement(const CoordInfo& info); // _158
	virtual void vf15C();
	virtual void vf160() { mLastAnimFrame = GetAnimFrame(); }
	// the animation crossed frame f during the last update
	BOOL PassedAnimFrame(f32 f) { return mLastAnimFrame < f && GetAnimFrame() >= f; }
	virtual void UpdateObject(u32 frames); // _164
	virtual void vf168(u32 frames);        // _168, steps the two queued material colors to their targets
	virtual void vf16C(u32 frames);        // _16C, empty
	// queues the model on the scene draw list; the view argument is unused in the
	// body but callers pass it: DrawWithView hands its view through (retail emits
	// no argument setup), the DrawGroundShadow call sites pass NULL (li r4, 0)
	virtual void vf170(Mtx view);
	virtual void DrawObject();                                       // _174
	virtual void DrawWithView(Mtx view);                             // _178
	virtual void DrawReflection(Mtx view);                           // _17C
	virtual void DrawGroundShadow(f32 opacity);                      // _180
	virtual void DrawGroundShadowAt(const Vec* origin, f32 opacity); // _184
	virtual void DrawObjectEffects();                                // _188
	virtual void DrawCollisionShapes();                              // _18C
	virtual void DrawScreenOverlay();                                // _190
	virtual void DrawDebugStatus();                                  // _194
	virtual void vf198(f32 margin, f32 alpha, u32 color);            // _198, frames the on-screen bounds while hovered
	virtual void vf19C(u32 color, f32 z, f32 x, f32 y);              // _19C, CGame::DrawHud calls it on its mHudObject
	// _1A0, as on the GameCube: SYSCALL_SET_OBJSTAT's 0x20000 passes the object's material bits
	virtual void ApplyMaterialPresets(const u32* flags);
	// _1A4, the material fade the plug and the attachments implement; the GameCube had it at _DC
	virtual void SetDestinationAlpha(BOOL enabled, u8 value);
	virtual void vf1A8(f32 value);               // takes the stage's ambient level; LoadFromPlacement passes it
	virtual void SetDiffuseColor(GXColor color); // _1AC, by value: the carry code materializes a copy on the caller's stack
	virtual Vec GetCameraTarget();               // _1B0, where a camera looks at this object
	virtual void SetBaseMtx(Mtx mtx);            // _1B4, keeps a copy of mtx and points mBaseMtxPtr at it
	virtual void ClearBaseMtx();                 // _1B8
	virtual void vf1BC(s32 mode);
	virtual void SetCullMode(s32 mode); // _1C0, the floor reflection draws with 1
	virtual void ResetCullMode();       // _1C4, and puts it back after
	virtual u32 TestFloorCollision(const Vec* from, const Vec* to, f32 radius, f32 height, Vec* push, Vec* contact, s32* cursor,
	                               s32 arg7);                         // _1C8, cursor walks the floor list between calls, -1 ends it
	virtual s32 OnPlayerContact(const CVec& displacement, s32 value); // _1CC
	virtual BOOL TestFloorCrossing(const Vec& start, const Vec& end); // _1D0
	virtual void ProjectOffsetToScreen(const Vec* offset, f32* x, f32* y, f32* z, CCamera* camera); // _1D4
	virtual f32 GetFloorXZExtent();                                                                 // _1D8
	virtual f32 GetCollisionHeight();                                                               // _1DC
	// _1E0, the object's bounds on screen under camera, the GameCube's; FALSE when it is out of view
	virtual BOOL ProjectVisibleBounds(f32* width, f32* height, CCamera* camera, f32 radius, f32 objectHeight);
	virtual BOOL IsOutsideCameraDepth(CCamera* camera);                  // _1E4, TRUE when the model lies outside the camera's depth range
	virtual s32 HandleEventCommand(s32 count, s32* args);                // _1E8
	virtual const void* GetEventScript();                                // _1EC
	virtual void SetColor(s32 blend, u8 r, u8 g, u8 b, f32 time);        // _1F0
	virtual void OnPushDisplacement(const Vec& displacement);            // _1F4
	virtual BOOL ReceivePlugPower(f32 amount);                           // _1F8
	virtual void OnHitFromPosition(const Vec& position, f32 strength);   // _1FC
	virtual void OnSquirterHit(const Vec* contact, s32 value, s32 tint); // _200
	virtual BOOL OnItemUsed(const Vec* position, s32 value);             // _204
	// _208, Update tells each live object every frame whether the pointer is on it, with the pointer's
	// motion and speed on the screen
	virtual s32 vf208(const Vec* pointer, const Vec* motion, u8 over, f32 speed);
	virtual void PauseSounds(f32 fade);                       // _20C, empty; PauseGameSounds calls it on every live object
	virtual void ResumeSounds(f32 fade);                      // _210, empty; ResumeGameSounds' counterpart
	virtual void OnMoveRequest();                             // _214, runs ahead of the three requests below
	virtual void RequestRotationY(f32 y);                     // _218
	virtual void RequestRotateY(f32 target, f32 speed);       // _21C
	virtual void RequestMoveDir(const Vec* dir, f32 speed);   // _220
	virtual BOOL HasModel();                                  // _224
	virtual nw4r::g3d::ResNode GetResNodeOrFirst(u32 index);  // _228, the first node when index is out of range
	virtual nw4r::g3d::ResNode FindResNode(const char* name); // _22C
	virtual CVec GetJointPos(nw4r::g3d::ResNode node);        // _230
	virtual CVec GetJointPos(const char* name);               // _234
	virtual CVec GetJointPos(u32 index);                      // _238
	virtual CVec GetJointWorldPos(const char* name);          // _23C
	virtual CVec GetJointWorldPos(u32 index);                 // _240
	virtual CVec* GetPos();                              // _244, &mMoveTranslate; the GameCube-named reading of this slot was GetPosition
	virtual CVec GetJointTranslate(const char* name);    // _248
	virtual CVec GetJointTranslate(u32 index);           // _24C
	virtual CVec GetJointScale(nw4r::g3d::ResNode node); // _250, the scale in the node's world matrix
	virtual void GetJointScale(nw4r::g3d::ResNode node, Vec* out); // _254
	virtual CVec* GetScale();                                      // _258
	virtual f32 GetPosX();                                         // _25C
	virtual f32 GetPosY();                                         // _260
	virtual f32 GetPosZ();                                         // _264
	virtual f32 GetRotX();                                         // _268
	virtual f32 GetRotY();                                         // _26C
	virtual f32 GetRotZ();                                         // _270
	virtual f32 GetScaleX();                                       // _274
	virtual f32 GetScaleY();                                       // _278
	virtual f32 GetScaleZ();                                       // _27C
	// _280, resolves this kind's parameter record for the passed ints (cjanim's helper
	// packs them into a u64 key, four bits per arg) and hands the record's node name to
	// GetResNode(name), or GetResNode(0) when there is none
	virtual nw4r::g3d::ResNode vf280(s32 count, s32* args);
	virtual nw4r::g3d::ResNode vf284(s32 count, s32* args); // _284, forwards to vf280
	// _288, the same lookup, then GetJointWorldPos(name), or GetJointWorldPos(0) without one
	virtual CVec vf288(s32 count, s32* args);
	// CObj's
	virtual void ExecCallbackA(nw4r::g3d::ChrAnmResult* pResult, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj); // _0C
	virtual void ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj); // _10
	virtual void Release();                                                                                                     // _40
	virtual nw4r::g3d::ResNode GetResNode(const char* name);                                                                    // _50
	virtual nw4r::g3d::ResNode GetResNode(u32 index);                                                                           // _54
	virtual nw4r::g3d::ResNode GetResNode();                                                                                    // _58
	virtual void SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate);                                    // _108
	virtual void ClearAnim();                                                                                                   // _110
	virtual void ExecCallback_CALC_MAT(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param, void* info);        // _148

	// empties the queue of anims waiting behind the current one
	void ClearAnimQueue()
	{
		mAnimHead = 0;
		for (s32 i = 0; i < 4; i++) {
			mAnimSlots[i].mAnim = -1;
		}
	}
	// queues an anim in the first free slot from the head on, dropped when all four are taken
	void PushAnim(s32 anim, s16 a, s16 b)
	{
		for (s32 i = 0; i < 4; i++) {
			XObjAnimSlot* slot = &mAnimSlots[(mAnimHead + i) % 4];
			if (slot->mAnim == -1) {
				slot->mAnim = anim;
				slot->mA    = a;
				slot->mB    = b;
				return;
			}
		}
	}
	BOOL HasQueuedAnim() const
	{
		for (s32 i = 0; i < 4; i++) {
			if (mAnimSlots[(mAnimHead + i) % 4].mAnim != -1) {
				return TRUE;
			}
		}
		return FALSE;
	}
	// takes the first queued anim from the head on and moves the head past it
	void PopAnim(s32& id, u16& frame, s16& rate)
	{
		for (s32 i = 0; i < 4; i++) {
			s32 j = (mAnimHead + i) % 4;
			if (mAnimSlots[j].mAnim != -1) {
				id                  = mAnimSlots[j].mAnim;
				frame               = mAnimSlots[j].mA;
				rate                = mAnimSlots[j].mB;
				mAnimSlots[j].mAnim = -1;
				mAnimHead           = (j + 1) % 4;
				return;
			}
		}
	}

	// the kind record's category and item, s16 like the record's fields
	static s16 GetDataCategory(const UnkObjData* data)
	{
		if (data != NULL) {
			return data->mCategory;
		}
		return 0;
	}
	static s16 GetDataItem(const UnkObjData* data)
	{
		if (data != NULL) {
			return data->mItemIndex;
		}
		return 0;
	}
	// the object's kind, -1 without its data record
	s32 GetCategory() const
	{
		if (mAttr.mObjData != NULL) {
			return GetDataCategory(mAttr.mObjData);
		}
		return -1;
	}
	s16 GetLookPriority() const { return mAttr.mObjData != NULL ? mAttr.mObjData->mLookPriority : 0; }
	s16 GetLookRange() const { return mAttr.mObjData != NULL ? mAttr.mObjData->mLookRange : 0; }
	// (_9C SetScale(f32) scales all three axes alike, _11C GetAnimId returns mAnimId, _134 IsAnimDone is TRUE once
	// the next step passes the end frame; see the slot comments)
	// which pool of XOBJS the object's data record puts it in, -1 before it has one (the GameCube XObj's inline)
	s32 GetPool() const { return mAttr.mObjData != NULL ? GetObjDataPool(mAttr.mObjData) : -1; }
	// the object id of its placement, -1 without one (the GameCube XObj's inline)
	s32 GetKind() const { return mAttr.mPlacement != NULL ? mAttr.mPlacement->mObjectId : -1; }
	// the item its data record names, -1 without one (the GameCube XObj's inline)
	s16 GetItem() const { return mAttr.mObjData != NULL ? GetDataItem(mAttr.mObjData) : -1; }
	// the item index its data record names, -1 before it has one (the GameCube XObj's inline)
	s32 GetObjFlags() const { return mAttr.mObjData != NULL ? GetObjDataFlags(mAttr.mObjData) : -1; }

	// starts the object's event script unless the player blocks events (xobjevent.h)
	void TriggerEvent(s16 useValue, s16 hitValue);

	// picks the kind's animation event callback (0x800BD064, name invented)
	void AssignAnimEventCallback();

	BOOL IsFloorOn(s32 i) const { return (1 << i) & mFloorMasks[0]; }
	void ClearFloor(s32 i) { mFloorMasks[0] &= ~(1 << i); }

	CStatus64 mStatus;  // _150
	CoordInfo mCoord;   // _160
	AttrInfo mAttr;     // _168
	XObjFloor* mFloors; // _174, the object's collision floor list
	u32 mFloorMasks[2]; // _178, a bit per floor, one mask per group (the GameCube's _250)
	s32 mStageIndex;    // _180, the object's slot in XOBJS's object table
	s32 mPoolIndex;     // _184, its slot in its pool
	bool _188;          // _188, Update steps the object through vf16C alone while it is set and there is no base matrix
	u8 _189[0x18C - 0x189];
	s32 _18C; // _18C, Update lets the scope pick objects with it set (>= 0) and plays its sounds for them, -1 for none
	// _190, the animation event callback for the object's kind; AssignAnimEventCallback
	// (cjanim.cpp) sets it, the animation stepper calls it at the events' frames
	void (*mAnimEventCallback)(XObj* object, s32 kind, f32 prev, f32 frame);
	s32 mPlacementParam0; // _194, the placement entry's, copied on load; its meaning is up to the kind
	s32 mPlacementParam1; // _198
	CVec mLastPos;        // _19C
	Vec mLastRot;         // _1AC, the last update's rotation, ResetObjectState refills it from mMoveRotate
	f32 mLastAnimFrame;   // _1B8, the frame the animation had after the last update
	s32 mHitFloorIndex;   // _1BC
	XObjEdge mEdges[32];  // _1C0, one per floor
	// _640, the collision floors' reach on the ground plane: [0] the wider of the x and z radii,
	// [1] the narrower; UpdateObjectFloorXZExtent fills both with NAN while there are no floors
	f32 mFloorXZExtent[2];    // xobj_chr.cpp reads them by index, [0] is GetFloorXZExtent's
	f32 mFloorHeights[32];    // _648, a height per floor
	f32 mMaxFloorHeight;      // _6C8, NAN while there is none
	f32 mSelectedFloorHeight; // _6CC, highest active floor, NaN when none is active
	s32 mSelectedFloorIndex;  // _6D0
	BOOL mScreenBoundsValid;  // _6D4, the four below hold the object's bounds on screen
	s32 _6D8;                 // _6D8, vf208 stores the pointer's over flag here
	s32 _6DC;                 // _6DC, set when the pointer swept across the bounds within one frame
	f32 mScreenTop;           // _6E0
	f32 mScreenBottom;        // _6E4
	f32 mScreenLeft;          // _6E8
	f32 mScreenRight;         // _6EC
	f32 mFloorTop;            // _6F0, the floors' highest top edge, NAN while none projected
	u8 _6F4[0x6F8 - 0x6F4];
	CVec mToppleOffset; // _6F8
	// _708, the map triangle under the object and its height; cjanim's floor queries refresh it
	XObjMapHit mFloorHit;
	CVec mVec714; // _714, the base the object's floor list hangs from in its local frame (the GameCube's mToppleOffset role: the cjanim
	              // floor routines add the floors' center offsets to it)
	CEvt mEvt;    // _724
	const void* mEventScript;   // _790, the event script the object starts when used
	s32 mAnimHead;              // _794, the slot PushAnim probes first
	XObjAnimSlot mAnimSlots[4]; // _798, anims queued to play after the current one
	CAnmQueue mAnmQueue;        // _7B8
	CJArchive mArchive;         // _820
	Mtx mBaseMtx;               // _968, SetBaseMtx's copy
	MtxP mBaseMtxPtr;           // _998, NULL or mBaseMtx
	u32 _99C;                   // _99C, ResetObjectState clears it
	s32 mReleaseCountdown;      // _9A0, >0 ticks down to a Release call while the keep flag is clear
	s32 _9A4;                   // _9A4, the end of a script it owns clears it
};
STATIC_ASSERT(sizeof(XObj) == 0x9A8);

// one of an actor's eight joint parts, the GameCube's XObjJointPart; the ctor's NULL
// store at _00 is the ResNode default constructor
// the base of the people and toys, the GameCube class behind the Wii XObj; member offsets
// come from the ctor's vptr stores and ResetForNewGame's clear list, sizes +0x28 over the
// GameCube's through the look block, then the Wii AnimSfx/AnimSfxActor pair and mParts
class XObjActor : public XObj {
public:
	XObjActor();
	void ResetMovementStep();
	virtual ~XObjActor();
	virtual void ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj);
	virtual void Release();
	virtual void InitializeObject();
	virtual void ResetForNewGame();
	virtual void ResetObjectState();
	virtual BOOL LoadFromPlacement(const CoordInfo& info);
	virtual void UpdateObject(u32 frames);
	virtual void vf16C(u32 frames);
	virtual void DrawObject();
	virtual void DrawScreenOverlay();
	virtual void DrawDebugStatus();
	virtual Vec GetCameraTarget();
	virtual s32 OnPlayerContact(const CVec& displacement, s32 value);
	virtual s32 HandleEventCommand(s32 count, s32* args);
	virtual void OnPushDisplacement(const Vec& displacement);
	virtual void OnHitFromPosition(const Vec& position, f32 strength);
	virtual void PauseSounds(f32 fade);
	virtual void ResumeSounds(f32 fade);
	virtual void UpdateAfterAnim(u32 frames);
	virtual void RunStateHandler(u32 frames) = 0;
	virtual void ClearStateHandler()         = 0;
	virtual void UpdateGroundMovement(u32 frames);
	virtual void ProcessPendingEvents(u32 frames) = 0;
	virtual void ResetActorState();
	virtual BOOL IsHitPending();
	virtual void UpdateAnimationSounds(f32 frame);
	virtual nw4r::g3d::ResNode GetHeadJoint();
	virtual CVec GetHeadWorldPosition();
	virtual f32 GetMaxHeadYaw();
	virtual f32 GetMinHeadYaw();
	virtual f32 GetMaxHeadPitch();
	virtual f32 GetMinHeadPitch();
	f32 mHeading;           // _9A8, the way it walks
	f32 mMoveSpeed;         // _9AC, move speed
	f32 mFacing;            // _9B0, the yaw the model is turned to
	f32 _9B4;               // _9B4, set to PI in ResetForNewGame
	s32 mKindStep;          // _9B8, the kind's own step
	u32 mKindCounter;       // _9BC, cleared with mKindStep
	CStatus32 mActorStatus; // _9C0, 2 a sound is due, 0x2000 busy
	u32 _9C8;               // _9C8
	s32 _9CC;               // _9CC
	f32 _9D0;               // _9D0, set to 1.0 on reset
	f32 _9D4;               // _9D4, set to 1.0 on reset
	Vec mHitPos;            // _9D8
	Vec mHomePos;           // _9E4, where a knocked toy stood before it hopped away
	Vec mVelocity;          // _9F0
	f32 mHitStrength;       // _9FC
	f32 mFallSpeed;         // _A00, vertical speed added to y each tick
	f32 mGroundHeight;      // _A04, floor height under the actor plus the kind's offset
	s32 mCmd[20];           // _A08, the event command HandleEventCommand got and its args
	u8 _A58[4];
	s32 mMovePhase;  // _A5C, index into the movement speed cycle
	f32 _A60;        // _A60
	f32 _A64;        // _A64
	Vec _A68;        // _A68, set from the fourth Vec of the reset/init table
	s16 mAttachedId; // _A74, id of the attached object, -1 for none
	u8 _A76[0xA78 - 0xA76];
	XObj* mAttached;                  // _A78, the attached object
	Mtx mAttachedMtx;                 // _A7C, where the attached object is held
	XObj* mHeldObjects[2];            // _AAC, Mama can carry a pair
	XObjScnCamInitRec mHeadAimRecord; // _AB4, the head aim, as the player keeps it
	AnimSfx mSfx;                     // _B20, the sounds UpdateAnimationSounds plays
	AnimSfxActor mSfxActors[2];       // _B7C, the secondary sound slots
	s32 mLookMode;                    // _B94, 0 ahead, 1 at mLookTarget, 3 at mLookAngle
	f32 mHeadYaw;                     // _B98
	f32 mLookAngle;                   // _B9C
	f32 mLookRate;                    // _BA0
	const Vec* mLookTarget;           // _BA4
	f32 mHeadPitch;                   // _BA8
	XObjJointPart mParts[8];          // _BAC
	typedef void (XObjActor::*StateFunc)(u32 frames);
	StateFunc mState; // _D6C
};
STATIC_ASSERT(sizeof(XObjActor) == 0xD78);

// the plain object an XObjHBox carries
struct XObjHBoxPart {
	XObj mObj;              // _00
	f32 mHit;               // _9A8, set to 1 when chibi robo hits the box
	u8 _9AC[0x9B0 - 0x9AC]; // _9AC
	f32 mRange;             // _9B0
	s32 mSfx;               // _9B4, keyed off on a hit
};
STATIC_ASSERT(sizeof(XObjHBoxPart) == 0x9B8);

// a box that reads a second object (placement 36) and draws it inside itself
class XObjHBox : public XObj {
public:
	XObjHBox();
	virtual ~XObjHBox();

	virtual void Release();                                            // _40 override
	virtual void InitializeObject();                                   // _14C override, fn_801164D8
	virtual void ResetForNewGame();                                    // _150 override, fn_80116518
	virtual void ResetObjectState();                                   // _154 override
	virtual BOOL LoadFromPlacement(const CoordInfo& info);             // _158 override
	virtual void UpdateObject(u32 frames);                             // _164 override
	virtual void DrawWithView(Mtx view);                               // _178 override
	virtual void DrawGroundShadowAt(const Vec* origin, f32 opacity);   // _184 override
	virtual void DrawScreenOverlay();                                  // _190 override
	virtual s32 OnPlayerContact(const CVec& displacement, s32 flags);  // _1CC override
	virtual void OnHitFromPosition(const Vec& position, f32 strength); // _1FC override

	s32 mLoadState;     // _9A8
	f32 mRing;          // _9AC, draws the two rings while above 0
	XObjHBoxPart mPart; // _9B0
};
STATIC_ASSERT(sizeof(XObjHBox) == 0x1368);

// the stage camera object, the first of pool 0: its scene (_9A8) brings the stage's own camera, lights and fog
class XObjScnCam : public XObj {
public:
	XObjScnCam();
	virtual ~XObjScnCam();

	virtual void Release();                                // _40
	virtual void SetAnmScn(u32 id, f32 frame, f32 rate);   // _138
	virtual void ReleaseModelWork();                       // _13C
	virtual void InitializeObject();                       // _14C, only drops the scene, no base call in retail
	virtual BOOL LoadFromPlacement(const CoordInfo& info); // _158
	virtual void UpdateObject(u32 frames);                 // _164
	virtual void DrawObjectEffects();                      // _188

	nw4r::g3d::ScnRoot* m_pScnRoot; // _9A8
	Vec mAnimOffset;                // _9AC, zeroed when an event starts a scene camera animation (SetAnmScn)
	f32 mAnimAngle;                 // _9B8, DEG2RAD-scaled, zeroed with mAnimOffset
	u8 _9BC[0x9C0 - 0x9BC];
};
STATIC_ASSERT(sizeof(XObjScnCam) == 0x9C0);

// the light object: its dtor (0x800BE828) destroys CLight[8] at _9AC, the
// ctor (0x800BE364) is the XObj initialization plus that array
class XObjLight : public XObj {
public:
	XObjLight();
	virtual ~XObjLight();
	virtual void Release();          // _40
	virtual void InitializeObject(); // _14C

	virtual BOOL LoadFromPlacement(const CoordInfo& info); // _158
	virtual void UpdateObject(u32 frames);                 // _164, retail's is empty
	virtual void ResetObjectState();                       // _154

private:
	u32 m_9A8;         // ResetObjectState clears it
	CLight mLights[8]; // _9AC
	s32 mLightIds[8];  // _D0C, ResetObjectState fills it with -1
	u8 _D2C[0xD30 - 0xD2C];
};
STATIC_ASSERT(sizeof(XObjLight) == 0xD30);

// the map object: a word and a CTrigon behind the XObj members, then two
// 100-entry record lists the CPtcl unit's element types fill
class XObjMap : public XObj {
public:
	XObjMap();
	virtual ~XObjMap();

	virtual void Release();                                // _40
	virtual void InitializeObject();                       // _14C
	virtual void ResetObjectState();                       // _154
	virtual BOOL LoadFromPlacement(const CoordInfo& info); // _158
	virtual void UpdateObject(u32 frames);                 // _164
	virtual void DrawWithView(Mtx view);                   // _178
	virtual void DrawGroundShadow(f32 opacity);            // _180

	u8 _9A8[4];
	CTrigon mTrigon; // _9AC
	u8 mSortValid;   // _9EC, the grid below holds entries while it is set
	u8 _9ED[3];
	Vec mSortMin;   // _9F0, the trigon's bounds
	Vec mSortMax;   // _9FC
	f32 mSortCellX; // _A08, a tenth of the x span
	u8 _A0C[4];
	f32 mSortCellZ;                 // _A10, a tenth of the z span
	XObjMapListA mListA[10][10];    // _A14, a 10x10 cell grid over the sort bounds
	XObjMapListB mListB[10][10];    // _EC4
	nw4r::g3d::ScnProc* m_pScnProc; // the translucent draw proc LoadFromPlacement plants, InitializeObject clears it
	u8 _1378[0x80];                 // ResetObjectState drops every other word of the two 0x40 records
};
STATIC_ASSERT(sizeof(XObjMap) == 0x13F8);

// Full XObjChr definition lives in game/wii/xobjchr.h so it can include
// XAct*, Params, XObjPlug/Attachment*, XObjChrBase, and OXMenu cleanly.
class XObjChr;

struct XObjActor3Part {
	nw4r::g3d::ResNode mJoint; // _00
	XObj* mObj;                // _04
	Mtx mMtx;                  // _08
	u8 _38[0x68 - 0x38];

	void Clear() { mObj = NULL; }
};
STATIC_ASSERT(sizeof(XObjActor3Part) == 0x68);

// the three-object actor: like XObjChr it carries a dust pool (its own nested
// CPtclSet at _C3C), a CTexObj[2] at _1BF4 and an AnimSfx at _1E28
class XObjActor3 : public XObj {
public:
	class CPtclSet : public DustParticlePool {
	public:
		CPtclSet() { }
		~CPtclSet();
		virtual void vf08(CGs* gs); // _08
	};

	XObjActor3();
	virtual ~XObjActor3();
	virtual void Release();
	virtual void SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate);
	virtual void InitializeObject();
	virtual void ResetForNewGame();
	virtual void ResetObjectState();
	virtual BOOL LoadFromPlacement(const CoordInfo& info);
	virtual void UpdateObject(u32 frames);
	virtual void vf16C(u32 frames);
	virtual void DrawObject();
	virtual void DrawObjectEffects();
	virtual void DrawScreenOverlay();
	virtual void DrawDebugStatus();
	virtual s32 HandleEventCommand(s32 count, s32* args);
	virtual void OnHitFromPosition(const Vec& position, f32 strength);
	virtual void PauseSounds(f32 fade);
	virtual void ResumeSounds(f32 fade);
	virtual void UpdateAnimationSounds();

	void Kind0(u32 frames);
	void UpdateObjectGauge(u32 frames);
	void Kind2(u32 frames);
	void Kind3(u32 frames);
	void Kind4(u32 frames);
	void Kind5(u32 frames);
	void Kind6(u32 frames);
	void Kind7(u32 frames);
	void Kind8(u32 frames);
	void Kind9(u32 frames);
	void Kind10(u32 frames);
	void Kind11(u32 frames);
	void Kind12(u32 frames);
	void Kind13(u32 frames);
	void UpdateSpiderCounterPanel(u32 frames);
	void Kind15(u32 frames);
	void Kind16(u32 frames);
	void Kind17(u32 frames);
	void Kind18(u32 frames);
	void Kind19(u32 frames);

	CTpl mPanelTpl; // _9A8, the stage02 timer and spider counter panels
	f32 _BA0;
	f32 mMoveSpeed;
	f32 mKindTimer;
	f32 mHeading;
	s32 mKindStep;
	u32 _BB4;
	s32 mFrameCount;
	CStatus32 mActorFlags;
	s32 mEventCommand;
	s32 mEventArg1;
	s32 mEventArg2;
	s32 mEventArg3;
	u32 mExtraEventArgs[7];
	f32 mWindowLeft;
	f32 mWindowRight;
	f32 mOrbitAngle;
	f32 mOrbitX;
	f32 mOrbitHeight;
	f32 mOrbitZ;
	f32 mOrbitDistance;
	CVec _C0C;
	s32 mTimerFadeMode;
	f32 mTimerPanelAlpha;
	f32 mCountdownFrames;
	u8 mCountdownRunning;
	u8 _C29[0xC2C - 0xC29];
	s32 mCounterFadeMode;
	f32 mCounterPanelAlpha;
	s32 mSpiderCount;
	u8 _C38;
	u8 _C39[0xC3C - 0xC39];
	CPtclSet mDustPool; // _C3C
	CTexObj mTex[2];    // _1BF4
	EffectInstance* mGens[6];
	s32 mRumble;
	s32 mRumbleTimer;
	XObj* mHeld;
	s32 _1E20;
	s32 mSe;
	AnimSfx mSfx;             // _1E28
	XObjActor3Part mParts[8]; // _1E84
	u8 _21C4[0x21C8 - 0x21C4];
};
STATIC_ASSERT(sizeof(XObjActor3) == 0x21C8);

typedef void (XObjActor3::*XObjActor3Func)(u32 frames);

// XObjLeticker's recovered fields live in game/wii/xobjleticker.h

struct XObjActorToyPiece {
	s16 mId;    // _00, -1 for none
	s32 mState; // _04
	XObj* mObj; // _08
	Mtx mMount; // _0C
};
STATIC_ASSERT(sizeof(XObjActorToyPiece) == 0x3C);

// toys made of two more objects, read after the toy itself; the retail ctor
// (0x800C2404) calls the member ctors out of line: CStatus32 at _D78, the two
// embedded XObj at _D88 and _1730, CVec at _20DC and a second CStatus32 at
// _21E4. the GameCube keeps the pieces read in by id at the same tail
class XObjActorToy : public XObjActor {
public:
	XObjActorToy();
	virtual ~XObjActorToy();
	virtual void ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj);
	virtual void ExecCallback_CALC_WORLD(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param, void* info);
	virtual void Release();
	virtual void InitializeObject();
	virtual void ResetForNewGame();
	virtual void ResetObjectState();
	virtual BOOL LoadFromPlacement(const CoordInfo& info);
	virtual void ResetActorState();
	virtual void DrawObject();
	virtual void DrawScreenOverlay();
	virtual s32 HandleEventCommand(s32 count, s32* args);
	virtual void OnPushDisplacement(const Vec& displacement);
	virtual s32 vf208(const Vec* pointer, const Vec* motion, u8 over, f32 speed);
	virtual void OnMoveRequest();
	virtual void UpdateAfterAnim(u32 frames);
	virtual void RunStateHandler(u32 frames);
	virtual void ClearStateHandler();
	virtual void UpdateAnimationSounds(f32 frame);
	void ProcessPendingEvents(u32 frames); // _29C

	void StateCarry(u32 frames);
	void StateHitRecovery(u32 frames);
	void StatePickUp(u32 frames);
	BOOL IsFree();

	CStatus32 mHideKinds; // _D78, kinds queued to hide
	s32 mLoad;            // _D80
	u8 _D84[4];
	XObj mFirst;                  // _D88
	XObj mSecond;                 // _1730
	s32 mShownPart;               // _20D8
	CVec mPendingMove;            // _20DC
	s32 _20EC;                    // _20EC, cleared with mPendingMove
	XObjActorToyPiece mPieces[4]; // _20F0
	XObj* _21E0;
	CStatus32 mKindFlags; // _21E4
	f32 _21EC;
	f32 _21F0;
	f32 _21F4;
	s32 _21F8;
	s32 _21FC;
	EffectInstance* _2200;
	f32 _2204;
};
STATIC_ASSERT(sizeof(XObjActorToy) == 0x2208);

// the people: the GameCube heads each tail with a StateFunc mState PTMF (0xC);
// the Wii drops it, every other member keeps its order and lands at
// GameCube+0xF4 -- the ctors' CStatus32 stores pin the offsets (retail Jenny
// 0x800C2844: {0,vt} at _D84 and _D8C; Mama/Papa/Tao: one at _D80; Deca: two
// at _D84/_D8C). Their destructors and head joints are inline: retail emits each
// class's vtable, RTTI, dtor thunk and the head joints with their own name strings
// in .sdata in the person's file, the destructor itself where the pools use it
class XObjActorJenny : public XObjActor {
public:
	XObjActorJenny();
	virtual ~XObjActorJenny() { }
	virtual void ExecCallback_CALC_WORLD(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param, void* info);
	virtual BOOL LoadFromPlacement(const CoordInfo& info);
	virtual void UpdateObject(u32 frames);
	virtual void UpdateAnim(f32 speed);
	virtual s32 HandleEventCommand(s32 count, s32* args);
	virtual nw4r::g3d::ResNode GetHeadJoint() { return FindResNode("head"); }
	virtual CVec GetHeadWorldPosition() { return GetJointWorldPos("head"); }
	virtual f32 GetMaxHeadPitch();
	virtual f32 GetMinHeadPitch();
	void RunStateHandler(u32 frames);
	void ClearStateHandler();
	void ResetActorState();
	void ProcessPendingEvents(u32 frames);
	void UpdateAfterAnim(u32 frames);
	void Drop();
	void StateNone(u32 frames);

private:
	f32 _D78;              // _D78, the GameCube's _C84
	f32 _D7C;              // _D7C, the GameCube's _C88
	u32 _D80;              // _D80, the GameCube's _C8C
	CStatus32 mJointFlags; // _D84, the GameCube's _C90, 4 head joint, 8 joint shown
	CStatus32 mHideKinds;  // _D8C, the GameCube's _C98, kinds queued to hide
	u8 mJointHidden;       // _D94, hides joint 0-3-0-0-4 below the head while drawn
	u8 _D95[0xD98 - 0xD95];
};
STATIC_ASSERT(sizeof(XObjActorJenny) == 0xD98);

// Mama/Papa/Tao have one CStatus32 at _D80; their other fields follow the
// GameCube layout shifted by the larger Wii actor base.
class XObjActorMama : public XObjActor {
public:
	XObjActorMama();
	virtual ~XObjActorMama() { }
	virtual void UpdateObject(u32 frames);
	void RunStateHandler(u32 frames);
	void ClearStateHandler();
	void ResetActorState();
	void ProcessPendingEvents(u32 frames);
	void UpdateAfterAnim(u32 frames);
	void Drop();
	void StateNone(u32 frames);
	virtual s32 HandleEventCommand(s32 count, s32* args);
	virtual nw4r::g3d::ResNode GetHeadJoint() { return FindResNode("neck_2"); }
	virtual CVec GetHeadWorldPosition() { return GetJointWorldPos("neck_2"); }
	virtual f32 GetMaxHeadYaw();
	virtual f32 GetMinHeadYaw();
	virtual f32 GetMaxHeadPitch();
	virtual f32 GetMinHeadPitch();

private:
	f32 _D78;
	s32 _D7C;
	CStatus32 mHideKinds;
};
STATIC_ASSERT(sizeof(XObjActorMama) == 0xD88);

class XObjActorPapa : public XObjActor {
public:
	XObjActorPapa();
	virtual ~XObjActorPapa() { }
	void RunStateHandler(u32 frames);
	void ClearStateHandler();
	void ResetActorState();
	void ProcessPendingEvents(u32 frames);
	void UpdateAfterAnim(u32 frames);
	void Drop();
	void StateNone(u32 frames);
	void StatePickUp(u32 frames);
	virtual s32 HandleEventCommand(s32 count, s32* args);
	virtual nw4r::g3d::ResNode GetHeadJoint() { return FindResNode("face"); }
	virtual CVec GetHeadWorldPosition() { return GetJointWorldPos("face"); }
	virtual f32 GetMaxHeadPitch();
	virtual f32 GetMinHeadPitch();
	BOOL IsFree();

private:
	f32 _D78;
	s32 _D7C;
	CStatus32 mHideKinds;
	u8 mJointShown;
	u8 _D89[0xD90 - 0xD89];
};
STATIC_ASSERT(sizeof(XObjActorPapa) == 0xD90);

class XObjActorTao : public XObjActor {
public:
	XObjActorTao();
	virtual ~XObjActorTao() { }
	virtual s32 HandleEventCommand(s32 count, s32* args);
	void ResetActorState();
	void ProcessPendingEvents(u32 frames);
	void UpdateAfterAnim(u32 frames);
	void Drop();
	void StateNone(u32 frames);
	void StatePickUp(u32 frames);
	void RunStateHandler(u32 frames);
	void ClearStateHandler();
	BOOL IsFree();
	nw4r::g3d::ResNode GetHeadJoint() { return FindResNode("seigyo"); }
	CVec GetHeadWorldPosition() { return GetJointWorldPos("seigyo"); }

private:
	f32 _D78;
	s32 _D7C;
	CStatus32 mHideKinds;
	Mtx mCarryMtx;
	Mtx mMountMtx;
	s16 mMountObjId;
	u8 _DEA[0xDEC - 0xDEA];
	s32 mMountState;
	XObj* mMountObj;
	u8 _DF4[0xDF8 - 0xDF4];
};
STATIC_ASSERT(sizeof(XObjActorTao) == 0xDF8);

class XObjActorDeca : public XObjActor {
public:
	XObjActorDeca();
	virtual ~XObjActorDeca() { }
	virtual void ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj);
	virtual void ExecCallbackC(nw4r::math::MTX34* pMtxArray, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj);
	virtual BOOL LoadFromPlacement(const CoordInfo& info);
	virtual void UpdateAnim(f32 frames);
	virtual void UpdateObject(u32 frames);
	virtual Vec GetCameraTarget();
	virtual s32 HandleEventCommand(s32 count, s32* args);
	virtual void ExecCallback_CALC_WORLD(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param, void* info);
	void ResetActorState();
	void ProcessPendingEvents(u32 frames);
	void UpdateAfterAnim(u32 frames);
	void StateHold(u32 frames);
	void StatePickUp(u32 frames);
	void RunStateHandler(u32 frames);
	void ClearStateHandler();
	nw4r::g3d::ResNode GetHeadJoint() { return FindResNode("obj13"); }
	CVec GetHeadWorldPosition() { return GetJointWorldPos("obj13"); }

private:
	f32 _D78;              // _D78, the GameCube's _C84
	f32 _D7C;              // _D7C, the GameCube's _C88
	u32 _D80;              // _D80, the GameCube's _C8C
	CStatus32 mJointFlags; // _D84, 4 head joint
	CStatus32 _D8C;        // _D8C, the GameCube's _C98
	f32 mJointYaw;         // _D94, eases toward mJointYawTarget in steps of 0.1
	f32 mJointYawTarget;   // _D98, command 3 sets PI (arg 0) or 0 (arg 1)
	u8 _D9C[0xDA0 - 0xD9C];
};
STATIC_ASSERT(sizeof(XObjActorDeca) == 0xDA0);

// one entry of XObjArmy's five-slot list at _9E4: retail element ctor
// 0x800C50E4 / dtor 0x800C50F8, stride 0x30; the ctor plants a CVec vptr at
// _14 and _24, so the list element carries a CVec at _08 and one at _18
struct XObjArmySlot {
	XObjArmySlot();
	~XObjArmySlot();

	s32 mActive; // _00
	u32 mLife;   // _04
	CVec mPos;   // _08
	CVec mVel;   // _18
	f32 mSpeed;  // _28
	s32 mPhase;  // _2C

	void Move()
	{
		mPos.x += mSpeed * mVel.x;
		mPos.y += mSpeed * mVel.y;
		mPos.z += mSpeed * mVel.z;
	}
};
STATIC_ASSERT(sizeof(XObjArmySlot) == 0x30);

// the army object: the GameCube's layout shifted 0x28 behind the bigger XObj
class XObjArmy : public XObj {
public:
	typedef void (XObjArmy::*Func)();

	XObjArmy();
	virtual ~XObjArmy();
	virtual void ResetForNewGame();                               // _150
	virtual void ResetObjectState();                              // _154
	virtual void UpdateObject(u32 frames);                        // _164
	virtual void DrawObjectEffects();                             // _188
	virtual s32 HandleEventCommand(s32 argc, s32* args);          // _1E8
	virtual void OnHitFromPosition(const Vec& pos, f32 strength); // _1FC
	virtual void PauseSounds(f32 fade);                           // _20C
	virtual void ResumeSounds(f32 fade);                          // _210
	virtual void DrawLate();                                      // _28C
	virtual void UpdateAnimationSounds();                         // _290

	void StateMarch();
	void StateWait();
	void StateKnock();
	void StateFall();
	void StateGuard();

	Func mFunc;             // _9A8, what UpdateObject runs
	s32 mStep;              // _9B4
	s32 mTimer;             // _9B8
	f32 _9BC;               // _9BC
	u32 _9C0[2];            // _9C0
	CStatus32 mFlags;       // _9C8, 1 knocked down, 2 floors swapped, 0x80 silences the shots, 0x100 full volume
	CVec mGuardPos;         // _9D0, where it aims while on guard
	s32 mMode;              // _9E0, 1 marches, 2 guards a spot
	XObjArmySlot mShots[5]; // _9E4
	AnimSfx mSfx;           // _AD4
};
STATIC_ASSERT(sizeof(XObjArmy) == 0xB30);

// the spiders: the GameCube class (PAL layout) behind the Wii XObj, with the Wii AnimSfx and one word
// more after mRumbleTimer
class XObjSpider : public XObj {
public:
	XObjSpider();
	// inline: retail emits the vtable and its thunks with ExecCallbackB in xobjspider.cpp
	virtual ~XObjSpider() { }
	virtual void ExecCallbackB(nw4r::g3d::WorldMtxManip* pManip, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj); // _10
	virtual void SetAnim(s32 id, BOOL force, f32 frame, f32 rate, f32 blend, f32 blendRate);                                    // _108
	virtual void InitializeObject();                                                                                            // _14C
	virtual void ResetForNewGame();                                                                                             // _150
	virtual void ResetObjectState();                                                                                            // _154
	virtual BOOL LoadFromPlacement(const CoordInfo& info);                                                                      // _158
	virtual void UpdateObject(u32 frames);                                                                                      // _164
	virtual void DrawObject();                                                                                                  // _174
	virtual void DrawGroundShadow(f32 opacity);                                                                                 // _180
	virtual void DrawGroundShadowAt(const Vec* origin, f32 opacity);                                                            // _184
	virtual void DrawObjectEffects();                                                                                           // _188
	virtual void DrawScreenOverlay();                                                                                           // _190
	virtual void DrawDebugStatus();                                                                                             // _194
	virtual s32 OnPlayerContact(const CVec& displacement, s32 value);                                                           // _1CC
	virtual s32 HandleEventCommand(s32 count, s32* args);                                                                       // _1E8
	virtual void OnHitFromPosition(const Vec& from, f32 strength);                                                              // _1FC
	virtual void PauseSounds(f32 fade) { mSfx.Pause(fade); }                                                                    // _20C
	virtual void ResumeSounds(f32 fade) { mSfx.Resume(fade); }                                                                  // _210
	virtual void DrawLate();              // _28C, CGame::DrawScene's last pass
	virtual void UpdateAnimationSounds(); // _290, plays the sounds along the anim

	// the states, Update calls them by number
	void State0(u32 frames);
	void State1(u32 frames);
	void State2(u32 frames);
	void State3(u32 frames);
	void State4(u32 frames);
	void State5(u32 frames);
	void State6(u32 frames);
	void State7(u32 frames);
	void State8(u32 frames);
	void State9(u32 frames);

	void SetState(s32 state)
	{
		mPhase     = 0;
		mCounter   = 0;
		mPrevState = mState;
		mState     = state;
	}

	f32 mDir;                // _9A8, the way it walks
	f32 mSpeed;              // _9AC
	f32 mFacing;             // _9B0, eased toward mDir while it turns
	f32 _9B4;                // _9B4
	f32 mTurnSpeed;          // _9B8
	f32 mSavedDir;           // _9BC
	f32 mThreadAlpha;        // _9C0, 0 to 1
	f32 mRadius;             // _9C4, shadow size, also kept off the area edges
	f32 mFallSpeed;          // _9C8
	s32 mState;              // _9CC
	s32 mPhase;              // _9D0
	s32 mCounter;            // _9D4
	CStatus32 mFlags;        // _9D8
	s32 mPrevState;          // _9E0
	f32 mAnimStartFrame;     // _9E4, the frame SetAnim started the anim at
	s32 mWait;               // _9E8
	f32 _9EC;                // _9EC
	f32 _9F0;                // _9F0
	Vec mHitPos;             // _9F4, where it was hit from
	Vec mHome;               // _A00, y is the floor
	f32 mHitStrength;        // _A0C
	s32 mWall;               // _A10, 2 to 5 while it walks on a wall, on 3 it carries sideways
	s32 mHits;               // _A14, hits left
	s32 mMaxHits;            // _A18
	Vec mWallPos;            // _A1C
	Vec mTarget;             // _A28, where it walks to
	Vec mShotOrigin;         // _A34
	Vec mShotPosition;       // _A40
	u8 _A4C[0xA58 - 0xA4C];  // _A4C
	Vec mShotTo;             // _A58, where the carried model is shot at
	f32 mShotRange;          // _A64
	u8 _A68[0xA6C - 0xA68];  // _A68
	f32 mShotProgress;       // _A6C
	s32 mShotState;          // _A70
	s32 _A74;                // _A74
	Vec mAreaPos;            // _A78, corner of the area it stays in
	f32 mAreaWidth;          // _A84
	f32 mAreaDepth;          // _A88
	Vec mStartPos;           // _A8C
	f32 _A98;                // _A98
	s32 mCommand;            // _A9C, from the event scripts, 0 once handled
	s32 mArgs[5];            // _AA0
	u32 _AB4;                // _AB4
	CarryInfo mCarry;        // _AB8
	CarryInfo mSlotCarry;    // _AF4, mObj is the slot's model
	u8 mSlot;                // _B30, 255 for none
	u8 _B31[0xB3C - 0xB31];  // _B31
	s16 _B3C;                // _B3C
	s32 _B40[4];             // _B40
	s32 _B50[3];             // _B50
	u8 _B5C[0xB7C - 0xB5C];  // _B5C
	s16 _B7C;                // _B7C
	s32 _B80;                // _B80
	s16 mEffectId;           // _B84, a stage object it holds on its node
	XObj* mEffect;           // _B88
	s32 mEffectOn;           // _B8C
	Mtx mEffectMtx;          // _B90
	s32 mHitState;           // _BC0
	s32 mHitTimer;           // _BC4
	s32 mDroppedSpiderIndex; // _BC8, FindNearbyDroppedSpider's pool index
	s32 mRumble;             // _BCC
	s32 mRumbleTimer;        // _BD0
	s32 mSoundDelay;         // _BD4, frames after the load before its anim sounds play, half a second
	AnimSfx mSfx;            // _BD8
	SpiderTie mTies[8];      // _C34
	u8 _DF4[4];              // _DF4
};
STATIC_ASSERT(sizeof(XObjSpider) == 0xDF8);

// the fx_spider_01 a small spider carries around (the GameCube's XObjSpiderSmallFx)
struct XObjSpiderSmallFx {
	CVec mPos;         // _00
	CVec _10;          // _10
	f32 mRotY;         // _20
	f32 _24;           // _24
	u32 mState;        // _28, its anim, 1 and 3 play one, 10 puts it away
	s32 _2C;           // _2C
	CStatus32 mStatus; // _30, 1 shown
};
STATIC_ASSERT(sizeof(XObjSpiderSmallFx) == 0x38);

// the small spiders, npc_spider_2: the GameCube class behind the Wii XObj, with the Wii AnimSfx and one word
// more in front of it
class XObjSpiderSmall : public XObj {
public:
	XObjSpiderSmall();
	// inline: retail emits the vtable and its thunks in xobjspidersmall.cpp
	virtual ~XObjSpiderSmall() { }
	virtual void Release();                                            // _40
	virtual void InitializeObject();                                   // _14C
	virtual void ResetForNewGame();                                    // _150
	virtual void ResetObjectState();                                   // _154
	virtual BOOL LoadFromPlacement(const CoordInfo& info);             // _158
	virtual void UpdateObject(u32 frames);                             // _164
	virtual void DrawObject();                                         // _174
	virtual void DrawGroundShadow(f32 opacity);                        // _180
	virtual void DrawGroundShadowAt(const Vec* origin, f32 opacity);   // _184
	virtual void DrawObjectEffects();                                  // _188
	virtual void DrawScreenOverlay();                                  // _190
	virtual void DrawDebugStatus();                                    // _194
	virtual s32 OnPlayerContact(const CVec& displacement, s32 value);  // _1CC
	virtual s32 HandleEventCommand(s32 count, s32* args);              // _1E8
	virtual void OnHitFromPosition(const Vec& position, f32 strength); // _1FC
	virtual void PauseSounds(f32 fade) { mAnimSfx.Pause(fade); }       // _20C
	virtual void ResumeSounds(f32 fade) { mAnimSfx.Resume(fade); }     // _210
	virtual void DrawLate();                                           // _28C, CGame::DrawScene's last pass
	virtual void UpdateAnimationSounds();                              // _290

	void State0(u32 frames);
	void State1(u32 frames);
	void State2(u32 frames);
	void State3(u32 frames);
	void State4(u32 frames);
	void State5(u32 frames);
	void State6(u32 frames);
	void State7(u32 frames);
	void State8(u32 frames);
	void State9(u32 frames);

	void FindWebs(); // collects the stage's webs, the first spider's job
	void TakeWeb();  // claims the first free web

	bool InArea(const Vec& pos)
	{
		f32 x     = pos.x;
		f32 z     = pos.z;
		f32 left  = mAreaPos.x + mRadius;
		f32 right = mAreaPos.x + mAreaWidth - mRadius;
		f32 near  = mAreaPos.z + mRadius;
		f32 far   = mAreaPos.z + mAreaDepth - mRadius;
		if (left > x || right < x || near > z || far < z) {
			return false;
		}
		return true;
	}

	void Wander(s32 step)
	{
		mWalkTarget.x = 12.0f + mHome.x - rand() % 2400 / 100.0f;
		mWalkTarget.y = mHome.y;
		mWalkTarget.z = 12.0f + mHome.z - rand() % 2400 / 100.0f;
		mStep         = step;
		mWalkSpeed    = 0.3f;
		SetAnim(2, FALSE, 0.0f, 1.0f, 0.0f, 15.0f);
	}

	void ClampSpeed()
	{
		if (mWalkSpeed < 0.08f) {
			mWalkSpeed = 0.08f;
		} else if (mWalkSpeed > 1.1f) {
			mWalkSpeed = 1.1f;
		}
	}

	void SetState(s32 state)
	{
		mStep      = 0;
		mTimer     = 0;
		mPrevState = mState;
		mState     = state;
	}

	f32 mWalkHeading;        // _9A8, the way it walks
	f32 mWalkSpeed;          // _9AC
	f32 _9B0;                // _9B0
	f32 mTurnSpeed;          // _9B4
	u8 _9B8[0x9BC - 0x9B8];  // _9B8
	f32 _9BC;                // _9BC
	f32 mRadius;             // _9C0
	f32 mFallSpeed;          // _9C4
	f32 mScale;              // _9C8
	f32 mTargetScale;        // _9CC, the scale it grows to
	s32 mState;              // _9D0
	s32 mStep;               // _9D4
	s32 mTimer;              // _9D8
	CStatus32 mSpiderStatus; // _9DC, 1 hit, 2 knocked over, 0x40 shadow, 0x800000 grabbed
	s32 mPrevState;          // _9E4
	u32 _9E8;                // _9E8
	f32 _9EC;                // _9EC
	f32 _9F0;                // _9F0
	Vec mHitPos;             // _9F4
	Vec mHome;               // _A00
	f32 mHitStrength;        // _A0C
	s32 mHitsLeft;           // _A10
	s32 mMaxHits;            // _A14
	Vec _A18;                // _A18
	Vec mWalkTarget;         // _A24, where it walks to
	Vec mAreaPos;            // _A30, corner of the area it walks in
	f32 mAreaWidth;          // _A3C
	f32 mAreaDepth;          // _A40
	Vec mTargetPos;          // _A44
	f32 mTargetRadius;       // _A50
	s32 mStage;              // _A54
	s32 mEvtArgs[6];         // _A58, from HandleEventCommand
	u32 _A70;                // _A70
	XObjSpiderSmallFx mFx;   // _A74
	XObj* mFxObj;            // _AAC
	u8 mFxIndex;             // _AB0, 255 for none
	u8 _AB1[0xAB4 - 0xAB1];  // _AB1
	f32 mClingAngle;         // _AB4, the angle it sits at around the robot
	f32 mShakeStrength;      // _AB8
	s32 mDrainTimer;         // _ABC, frames to the next battery drain
	f32 mHoldTime;           // _AC0, how long it holds on
	Vec mClingOffset;        // _AC4
	u8 _AD0;                 // _AD0
	u8 _AD1[0xAD4 - 0xAD1];  // _AD1
	s32 mPrevBgm;            // _AD4, the bgm it took over from
	f32 mPrevBgmVolume;      // _AD8
	s32 mLoadPoolIndex;      // _ADC
	s32 mTimeMode;           // _AE0
	s32 mAreaGraceTimer;     // _AE4
	s32 mWarpsLeft;          // _AE8
	s32 mBattleBgmState;     // _AEC
	s32 _AF0;                // _AF0
	AnimSfx mAnimSfx;        // _AF4
};
STATIC_ASSERT(sizeof(XObjSpiderSmall) == 0xB50);

// the big spider, npc_spider_3: the GameCube class behind the Wii XObj with the Wii AnimSfx
class XObjSpiderBoss : public XObj {
public:
	XObjSpiderBoss();

	void ResetPatrolArea()
	{
		mAreaPos.x = -200.0f;
		mAreaPos.y = 0.0f;
		mAreaPos.z = -200.0f;
		mAreaWidth = 400.0f;
		mAreaDepth = 400.0f;
	}
	// inline: retail emits the vtable and its thunks in xobjspiderboss.cpp
	virtual ~XObjSpiderBoss() { }
	virtual void InitializeObject();                                   // _14C
	virtual void ResetForNewGame();                                    // _150
	virtual void ResetObjectState();                                   // _154
	virtual BOOL LoadFromPlacement(const CoordInfo& info);             // _158
	virtual void UpdateObject(u32 frames);                             // _164
	virtual void DrawObject();                                         // _174
	virtual void DrawGroundShadow(f32 opacity);                        // _180
	virtual void DrawGroundShadowAt(const Vec* origin, f32 opacity);   // _184
	virtual void DrawObjectEffects();                                  // _188
	virtual void DrawScreenOverlay();                                  // _190
	virtual void DrawDebugStatus();                                    // _194
	virtual s32 OnPlayerContact(const CVec& displacement, s32 value);  // _1CC
	virtual s32 HandleEventCommand(s32 count, s32* args);              // _1E8
	virtual void OnHitFromPosition(const Vec& position, f32 strength); // _1FC
	virtual void PauseSounds(f32 fade) { mAnimSfx.Pause(fade); }       // _20C
	virtual void ResumeSounds(f32 fade) { mAnimSfx.Resume(fade); }     // _210
	virtual void UpdateAnimationSounds();                              // _28C

	void State0(u32 frames);
	void State1(u32 frames);
	void State2(u32 frames);
	void State3(u32 frames);
	void State4(u32 frames);

	void SetState(s32 state)
	{
		mStep      = 0;
		mTimer     = 0;
		mPrevState = mState;
		mState     = state;
	}

	f32 mHeading;             // _9A8
	f32 mSpeed;               // _9AC
	f32 mTargetRotY;          // _9B0
	f32 mRotSpeed;            // _9B4
	u8 _9B8[0x9BC - 0x9B8];   // _9B8
	f32 _9BC;                 // _9BC
	f32 mRadius;              // _9C0
	f32 mSpeedY;              // _9C4
	f32 _9C8;                 // _9C8
	f32 _9CC;                 // _9CC
	s32 mState;               // _9D0
	s32 mStep;                // _9D4
	s32 mTimer;               // _9D8
	CStatus32 mSpiderStatus;  // _9DC, 1 hit, 2 knocked over, 8 airborne, 0x2000000 frozen
	s32 mPrevState;           // _9E4
	u32 mActionTimer;         // _9E8
	f32 _9EC;                 // _9EC
	f32 _9F0;                 // _9F0
	Vec mHitPos;              // _9F4
	Vec mBasePos;             // _A00
	f32 mHitStrength;         // _A0C
	s32 mHits;                // _A10
	s32 mMaxHits;             // _A14
	Vec mPatrolTarget;        // _A18
	Vec mAreaPos;             // _A24
	f32 mAreaWidth;           // _A30
	f32 mAreaDepth;           // _A34
	Vec mStartPos;            // _A38
	f32 _A44;                 // _A44
	s32 mPatrolSelection;     // _A48
	s32 mAltAnimId;           // _A4C, the anim the sounds follow while 0x40000000 is set
	s32 mGrabCooldown;        // _A50
	s32 mCommand;             // _A54
	s32 mArgs[5];             // _A58
	u32 _A6C;                 // _A6C
	f32 _A70;                 // _A70
	f32 mEscapeInputStrength; // _A74
	s32 mDrainTimer;          // _A78
	f32 mEscapeRemaining;     // _A7C
	Vec _A80;                 // _A80
	s32 mGrabIntervalFrames;  // _A8C
	u32 mDamageStep;          // _A90
	s32 mBlinkTimer;          // _A94
	u8 _A98[0xABD - 0xA98];   // _A98
	u8 mPatrolEffectActive;   // _ABD
	u8 _ABE[0xAC0 - 0xABE];   // _ABE
	AnimSfx mAnimSfx;         // _AC0
	SpiderTie mParts[8];      // _B1C, the GameCube's XObjJointPart, the same shape
	u8 _CDC[4];               // _CDC
};
STATIC_ASSERT(sizeof(XObjSpiderBoss) == 0xCE0);

// XObjDust lives in game/wii/xobjflags.h, behind XObjFlags; XObjFree in game/wii/xobjfree.h

// the object's blob shadow: a dark fan (center plus a 33-point rim) over a fading
// ring of (outer, inner) vertex pairs, built once in the constructor (retail
// 0x800C6F60) and transformed per Draw (0x800C7130). Its dtor is 0x800BD66C.
// The retail ctor stores the vtable pointer behind the data at _A68, so the
// shadow's arrays live in a non-polymorphic base and the vptr lands after them.
struct CustomShadowData {
	Vec mCenter;              // _000
	Vec mCircle[33];          // _00C, unit rim: (cos(a), 0, sin(a)), a = i * step
	Vec mFan[34];             // _198, mCenter+mCircle in the Draw transform
	Vec mRing[66];            // _330, (rim, scaled rim) pairs
	Vec mRingTransformed[66]; // _648
	u32 mColors[66];          // _960, ring vertex colors: [2i] = alpha, [2i+1] = i
};
STATIC_ASSERT(sizeof(CustomShadowData) == 0xA68);

class CustomShadow : public CustomShadowData {
public:
	CustomShadow();
	void Draw(Vec pos, Vec scale, u32 alpha); // 0x800C7130

	virtual ~CustomShadow() { } // _A68 vtable
};
STATIC_ASSERT(sizeof(CustomShadow) == 0xA6C);

// the Wii object readers: retail RTTI names XObjRead, XObjReadAll and
// XObjReadOne, with XObjRead deriving from CThread and that from the SDK
// OSThread. The Wii knows only the all-list and single readers, no XObjReadAnm.

struct EffectInstance; // game/wii/ceffect.h

// the wire effect along the plug's cord, the GameCube's XObjWireEff: own anim,
// own effect instance and the spark timer XObjPlug::UpdateObject paces
class XObjWireEff : public XObj {
public:
	s32 mAnim;                  // _9A8, -1 when off
	f32 mRate;                  // _9AC
	s32 mEffect;                // _9B0, -1 when off
	EffectInstance* mGenerator; // _9B4
	s32 mSparkMode;             // _9B8
	s32 mSparkTimer;            // _9BC

	XObjWireEff() { }

	virtual ~XObjWireEff() { }             // _08 (weak)
	virtual void Release();                // _40
	virtual void ResetObjectState();       // _154
	virtual void UpdateObject(u32 frames); // _164
	virtual void DrawWithView(Mtx view);   // _178
};
STATIC_ASSERT(sizeof(XObjWireEff) == 0x9C0);
STATIC_ASSERT(offsetof(XObjWireEff, mSparkMode) == 0x9B8);

class XObjRead : public CThread {
public:
	// _00-_324 = CThread

	virtual ~XObjRead() { }                                                                                     // _08 (weak)
	virtual BOOL Create(OSThreadStartFunction func, void* param, u32 stackSize, OSPriority priority, u16 attr); // _0C
	virtual BOOL QueueRead(void* object, void* info);                                                           // _10
	virtual void RunRequestLoop();                                                                              // _14
	virtual void ProcessRequest(XObjReadReq* req);                                                              // _18
	virtual BOOL HasPendingReads();                                                                             // _1C

	// puts one read on the queue; both QueueReads and SpawnObjectFromPlacement inline it
	BOOL ReadStart(void* obj, void* info);

	CMsgQueue mQueue;     // _324
	XObjReadReq mReqs[8]; // _34C
};
STATIC_ASSERT(sizeof(XObjRead) == 0x390);
STATIC_ASSERT(offsetof(XObjRead, mQueue) == 0x324);
STATIC_ASSERT(offsetof(XObjRead, mReqs) == 0x34C);

// reads a whole object list; its destructor is defined in xobj_ut.cpp, which anchors the vtable
// there (retail folds the two reader vptrs off one base register in xobj_ut's __sinit)
class XObjReadAll : public XObjRead {
public:
	virtual ~XObjReadAll();                        // _08
	virtual void ProcessRequest(XObjReadReq* req); // _18
};

// reads one object
class XObjReadOne : public XObjRead {
public:
	virtual ~XObjReadOne();                           // _08
	virtual BOOL QueueRead(void* object, void* info); // _10
	virtual void ProcessRequest(XObjReadReq* req);    // _18
};

extern "C" {
void InitializeObjectPools(XOBJS* list);
void* ReadObjectListThread(void* arg);
void* ReadSingleObjectThread(void* arg);
BOOL HasPendingObjectReads();
extern XObjReadAll gAllObjectsReader;
extern XObjReadOne gSingleObjectReader;
// the map's floor under pos, searched from triangle start (-1: all); TRUE when one is there
BOOL fn_800C98E0(XObjMap* map, const Vec* pos, s32 start, XObjMapHit* hit);
void ClearActiveObjectFloors(XObj* object);
CVec ReflectVectorAboutNormal(const Vec* source, const Vec* normal);
void ResetActorLook(XObjActor* actor, f32 rate);
void ResetSpiderCoinBounces(void* unused);
void SelectHighestActiveFloor(XObj* object);
void SetActorLookAngle(XObjActor* actor, f32 angle, f32 rate);
void SetActorLookAtPosition(XObjActor* actor, const Vec* target, f32 rate);
void SetActorLookTarget(XObjActor* actor, const Vec* target, f32 rate);
void SpawnSpiderBounceCoin(Vec* position, Vec* target, s32 anim);
void UpdateObjectFloorHeights(XObj* object);
void UpdateObjectFloorXZExtent(XObj* object);
void UpdateSpiderCoinBounces(void* unused, u32 frames);
void fn_800AF12C(XObj* obj);
void fn_800B4988(XObj* object);
void ActivateWaitingKind43AActorsAtPosition(f32 x, f32 y, f32 z);
void CommandSpiderBossProjectiles(s32 mode);
s32 CountEmergedSmallSpiders();
s32 CountSmallSpidersGrabbingPlayer();
void DrawSmallSpiderWebEffect(XObjSpiderSmallFx* fx, u8 index);
void EnableSpiderBossCenterPart(void);
void EnableSpiderBossPartByIndex(s32 n);
CVec GetFloorContactPosition(XObj* object, s32 index, const Vec* offset);
f32 GetFloorFacingAngle(XObj* object, const Vec* pos, s32 index, s32 requireSegment, Vec* contact, Vec* normalOut);
bool IsSmallSpiderEffectAnimationFinished(XObjSpiderSmallFx* fx, u8 slot, u32 frames);
bool IsSpiderBossProjectileHitSuppressed(XObjSpiderBoss* spider);
void LaunchSpiderBossPartByIndex(s32 n);
void PlaySpiderBossAttachmentAnimation(s32 n);
BOOL QueryMapFloorHeight(XObj* object, f32 minHeight);
f32 QueryObjectFloorHeight(XObj* self, f32 radius, f32 height);
void ResetSmallSpiderWebEffect(XObjSpiderSmallFx* fx);
void ResetSpiderBossAttachment(void);
BOOL SetClampedPushPositionXZ(XObj* object, const Vec* direction, u8 axes, f32 x, f32 z);
void SetJunkUnkoFlag(s32 visible);
void StartSmallSpiderWebEffect(XObjSpiderSmallFx* fx, const CVec& pos);
void UpdateSmallSpiderWebEffect(XObjSpiderSmallFx* shot, u8 i, u32 frames, BOOL unused);
BOOL fn_800AF098(XObj* obj, const char* path);
void fn_80128998(XObjSpiderSmallFx* fx, const CVec& pos);
void fn_801289C8(XObjSpiderSmallFx* fx);
BOOL fn_80131DDC(XObjSpiderSmall* spider);
BOOL fn_80131DE8(XObjSpiderSmall* spider);
void fn_8013D0C8(void);
BOOL HasSpiderFinishedDeathAnimation(const XObjSpider* spider);
void fn_800C7F70(XObjMap* map);
void fn_800C807C(XObjMap* map);
}

#endif
