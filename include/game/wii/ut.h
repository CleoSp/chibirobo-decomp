#ifndef _GAME_WII_UT_H
#define _GAME_WII_UT_H

#include "revolution/gx.h"
#include "game/gmath.h"

// Vec and Mtx come from the SDK's mtx.h, which the includer reads first

// inline classes every module shares, names from RTTI and vtable symbols. each module
// gets its own weak copies. layouts are partial and the real header name is unknown

class CVec : public Vec {
public:
	CVec() { }
	CVec(f32 x, f32 y, f32 z)
	{
		this->x = x;
		this->y = y;
		this->z = z;
	}
	CVec(const Vec& v)
	{
		x = v.x;
		y = v.y;
		z = v.z;
	}
	CVec(const CVec& v)
	    : Vec(v)
	{
	}
	virtual ~CVec() { } // _08

	CVec operator+(Vec v) const; // in the dol, 0x80024B4C
	CVec operator-(Vec v) const; // in the dol, 0x80024A10
	CVec operator*(f32 s) const; // in the dol, 0x80024AE8
	CVec operator*(Vec v) const; // in the dol, 0x800B1558, per component
	CVec operator/(f32 s) const; // in the dol, 0x8003D020

	bool operator!=(Vec v) const { return x != v.x || y != v.y || z != v.z; }
	bool operator==(Vec v) const { return x == v.x && y == v.y && z == v.z; }

	void Set(f32 x, f32 y, f32 z)
	{
		this->x = x;
		this->y = y;
		this->z = z;
	}
	void Set(const Vec& v) { Set(v.x, v.y, v.z); }
	// in game/wii/cvec.h, they need the sdk's vec functions
	CVec& operator+=(const Vec& v);
	CVec& operator*=(f32 s);
	CVec& operator-=(const Vec& v);
	f32 Length() const;
	CVec& Normalize();

	// _0C vtable
};

typedef char CVec_size_check[sizeof(CVec) == 0x10 ? 1 : -1];

// the Wii's CVec sibling: same {x,y,z,vtable} shape with its own vtable. the retail
// CObjVec ctor (0x800BE7C0) stores this vtable for its first member and CVec vtables
// for the two behind it
class TVec : public CVec {
public:
	TVec() { }
	TVec(f32 x, f32 y, f32 z)
	    : CVec(x, y, z)
	{
	}
	virtual ~TVec() { } // _08
};

// a GXColor with a vtable, RTTI gives the base as "_GXColor"
class CColor : public _GXColor {
public:
	CColor() { }
	// the Wii sets a color one changed component at a time (the object color setters around
	// 0x800AE340 do it on the member). The conversion runs that on the new object's own,
	// still unset components: CObj::Init and CObj::Load compare against registers nothing wrote
	CColor(GXColor c) { Set(c.r, c.g, c.b, c.a); }
	CColor(u8 r, u8 g, u8 b, u8 a) { Set(r, g, b, a); }
	void Set(int r, int g, int b, int a)
	{
		if (this->r != r) {
			this->r = r;
		}
		if (this->g != g) {
			this->g = g;
		}
		if (this->b != b) {
			this->b = b;
		}
		if (this->a != a) {
			this->a = a;
		}
	}
	virtual ~CColor() { } // _08
	// a component is only written when it changes
	void Set(s32 r, s32 g, s32 b, s32 a)
	{
		if (this->r != r) {
			this->r = r;
		}
		if (this->g != g) {
			this->g = g;
		}
		if (this->b != b) {
			this->b = b;
		}
		if (this->a != a) {
			this->a = a;
		}
	}
	void Set(GXColor color) { Set(color.r, color.g, color.b, color.a); }
	void Set(u32 rgba) { Set((s32)(rgba >> 24), (s32)((rgba >> 16) & 0xFF), (s32)((rgba >> 8) & 0xFF), (s32)(rgba & 0xFF)); }

	// _04 vtable
};
typedef char CColor_size_check[sizeof(CColor) == 0x8 ? 1 : -1];

// the Wii splits the GameCube's 32-bit CStatus like CStatus64 (cstatus64.h): RTTI names CStatus32, derived from CBitStatus32,
// each with a vtable of its own (0x802E6948, 0x802E6960). The base's constructor clears the flags before the derived
// vtable goes in, the order the inlined constructors show (FbSubwin, 0x80033E0C)
class CBitStatus32 {
public:
	CBitStatus32() { mFlags = 0; }

	u32 mFlags; // _00
	// _04 vtable

	virtual ~CBitStatus32() { } // _08

	bool Check(u32 mask) const { return (mFlags & mask) != 0; }
	void Clear() { mFlags = 0; }
};

class CStatus32 : public CBitStatus32 {
public:
	virtual ~CStatus32() { }
};
typedef char CStatus32_size_check[sizeof(CStatus32) == 0x8 ? 1 : -1];

#include "game/wii/cstatus64.h"

#include "game/wii/cpad.h"

// game/wii/ut.cpp
extern "C" {
// walls, lines and triangles, mostly flat on the xz plane
int ResolveCircleWallCollisionXZ(const Vec* fromPos, const Vec* toPos, const Vec* wallA, const Vec* wallB, Vec* pos, Vec* contact,
                                 Vec* push, int corners, f32 radius);
// the GameCube's static LinePlane inline plus its t-class return, a real
// function here: UpdatePlayerPopperAction calls it with a line of its own
int IntersectLineWithPlane(Vec* p0, Vec* p1, Vec* point, Vec* normal, Vec* out);
// the Wii put the point first; the GameCube takes the triangle first
int IntersectVerticalLineWithTrianglePlane(Vec* pos, Vec* a, Vec* b, Vec* c, Vec* out);
int IntersectLinesXZ(const Vec* a, const Vec* b, const Vec* c, const Vec* d, Vec* out, u32 check);
void GetOutwardPerpendicularToEdge(Vec* a, Vec* b, Vec* c, Vec* out);
BOOL IsPointInsideQuadXZ(Vec* pos, Vec* a, Vec* b, Vec* c, Vec* d);
BOOL IsPointInsideTriangleXZ(Vec* pos, Vec* a, Vec* b, Vec* c);
f32 SignedTriangleArea2XZ(Vec* a, Vec* b, Vec* c);
void CalcTriangleNormal(Vec* a, Vec* b, Vec* c, Vec* normal);

// two matrix builders for billboards
void BuildBillboardMatrixWithZRotation(Mtx src, Mtx dst, f32 angle);
void BuildBillboardMatrixFromUp(Mtx src, Mtx dst);

// sprintf into a static buffer, half width to full width shift jis, and hex digits
char* FormatToStaticBuffer(const char* fmt, ...);
char* ConvertHalfWidthToFullWidthSJIS(const char* src, char* dst);
u32 ParseHexDigits(const char* str, s32 len);
// the Wii unit carries the two HSD matrix helpers itself; their GameCube twins
// are sysdolphin/baselib/mtx.c. Its HSD_MtxSRT has no parent_scale argument and
// otherwise builds the GameCube matrix.
void HSD_MtxGetScale(Mtx m, Vec* out);
void HSD_MtxSRT(Mtx m, Vec* scale, Vec* rotation, Vec* translation);
}

struct XObjFloor;

// game/wii/xobj_chr.cpp: floor, distance and stick helpers other files call
extern "C" {
Vec GetFloorExtent(XObjFloor* const* floors, s32 index);
Vec GetFloorCenterOffset(XObjFloor* const* floors, s32 index);
f32 GetFloorYawRadians(XObjFloor* const* floors, s32 index);
f32 GetHorizontalDistance(const Vec* from, const Vec* to);
f32 GetHeadingBetweenPositions(const Vec* from, const Vec* to);
f32 GetControlStickMagnitude(const CPadOne* pad);
}

#endif
