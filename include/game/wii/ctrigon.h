#ifndef _GAME_WII_CTRIGON_H
#define _GAME_WII_CTRIGON_H

// the empty destructors stay in the classes: Wii retail emits them as weak copies outside the classes' own files

#include "types.h"
#include "revolution/mtx.h"
#include "revolution/gx.h"

namespace nw4r {
namespace g3d {
class ScnMdl;
}
} // namespace nw4r

struct TRIGON_INFO;

// fills out[3] with world space corners
typedef void (*TrigonGetVtxFunc)(const TRIGON_INFO* tri, Vec* out);

// the Wii triangle: the GameCube one without the sort distance, plus the grid cell it
// sits in; the getters read the matrix at _10 and the fraction bits at _14
struct TRIGON_INFO {
	void* mVtx[3];            // _00, into the shape's position array
	TrigonGetVtxFunc mGetVtx; // _0C
	MtxP mMtx;                // _10, NULL when it's identity
	u16 mFrac;                // _14
	u16 mCell;                // _16, index into CTrigon::mCells
	u16 mAttr;                // _18, material "atr" user data
	u16 mFloorType;           // _1A, material "mat" user data (ground type)
	u32 mUserData;            // _1C, extra user data value
};
STATIC_ASSERT(sizeof(TRIGON_INFO) == 0x20);

// throwaway triangle used while parsing, counts what it lets through
class _trigonChecker : public TRIGON_INFO {
public:
	_trigonChecker()
	    : mNumOk(0)
	    , mNumNg(0)
	{
	}
	virtual ~_trigonChecker() { } // _08

	bool Check();

	// _00 TRIGON_INFO
	// _20 vtable
	s32 mNumOk; // _24
	s32 mNumNg; // _28
};
STATIC_ASSERT(sizeof(_trigonChecker) == 0x2C);

// a run of triangles in mTri that share a grid cell
struct TRIGON_CELL {
	TRIGON_INFO* mTri; // _00
	u32 mNum;          // _04
	f32 mMinY;         // _08
	f32 mMaxY;         // _0C
};
STATIC_ASSERT(sizeof(TRIGON_CELL) == 0x10);

// a model node's shapes and their materials, CTrigon keeps one per node; the panics name
// the limits NODE_TBL_SHP_MAXNUM and NODE_TBL_MAT_MAXNUM
struct TrigonNodeInfo {
	u16 mNum;
	u16 mShapes[400];
	u16 mMaterials[200];
};
STATIC_ASSERT(sizeof(TrigonNodeInfo) == 0x4B2);

// Wii CTrigon: the GameCube pool plus a grid of cells over the floor. XObjMap keeps one
// at _9AC; its ctor clears mTri and stores the vtable at _9E8. The destructor
// (retail 0x800BEB0C) is the minimal body
class CTrigon {
public:
	TRIGON_INFO* mTri;        // _00
	u32 mNum;                 // _04
	u32 mNumMax;              // _08
	u32 mAttrCount[2];        // _0C, triangle counts for attr 0 and attr 1
	Vec mMin;                 // _14
	Vec mMax;                 // _20
	TrigonNodeInfo* mNodeTbl; // _2C, freed by Release
	TRIGON_CELL* mCells;      // _30
	u16 mNumCells;            // _34
	u16* mCellOrder;          // _38, the order Search walks the cells in
	// _3C vtable

	CTrigon()
	    : mTri(NULL)
	{
	}
	virtual ~CTrigon() { } // _08

	int GetVtxSize(GXVtxDescList* desc, GXVtxAttrFmtList* fmt, int* pos, int* nrm, int* tex, int* clr);
	void Release();
	int Check(Vec* pos, int hint, f32* floorY);
	int SearchNear(Vec* pos, int hint, f32* floorY);
	int Search(Vec* pos, f32* floorY);
};
STATIC_ASSERT(sizeof(CTrigon) == 0x40);

extern "C" {
// builds the trigon's triangle records from a ScnMdl
TRIGON_INFO* fn_802BA4F4(CTrigon* trigon, nw4r::g3d::ScnMdl* model);
}

#endif
