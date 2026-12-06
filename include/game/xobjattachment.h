#ifndef _GAME_XOBJATTACHMENT_H
#define _GAME_XOBJATTACHMENT_H

#include "game/xobj.h"
#include "game/ccameraaction.h"

// the objects chibi robo carries around with him, class names from RTTI. XObjChr holds one
// of each, the plug and its cord first. offsets are usa, each XObj is 0x10 shorter in japan

// the wire effect along the plug's cord
class XObjWireEff : public XObj {
public:
	s32 mAnim;                 // _980, -1 when off
	f32 mRate;                 // _984
	s32 mEffect;               // _988, -1 when off
	HSD_Generator* mGenerator; // _98C
	s32 mLoosePlugEffect;      // _990, 0 for the trailing plug effect
	s32 mLoosePlugEffectTimer; // _994, frames until the next puff

	XObjWireEff();

	virtual ~XObjWireEff();        // _08 (weak)
	virtual void Release();        // _54
	virtual void vf98();           // _98
	virtual void vfA4(u32 frames); // _A4
	virtual void vfB0(Mtx view);   // _B0
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(XObjWireEff) == 0x988);
#else
STATIC_ASSERT(sizeof(XObjWireEff) == 0x998);
#endif

// one point of the cord, it steps like a CObjVec but has no vtable of its own
struct XObjPlugCordPoint {
	CVec mPos;    // _00
	CVec mTarget; // _10
	CVec mSpeed;  // _20

	XObjPlugCordPoint();
};
STATIC_ASSERT(sizeof(XObjPlugCordPoint) == 0x30);

// a spark that runs along the cord
struct XObjPlugCordNode {
	s32 mIndex;                    // _00, the point it's on
	CVec mPos;                     // _04
	CInterpolationEaseInOut mStep; // _14
	f32 mDistance;                 // _30, along the current segment
	CVec mDir;                     // _34
	s32 mState;                    // _44, 1 while running
	s32 mMode;                     // _48, 1 starts at the far end, -1 at point 0

	~XObjPlugCordNode();
};
STATIC_ASSERT(sizeof(XObjPlugCordNode) == 0x4C);

struct XObjPlugCordNodes {
	XObjPlugCordNode mNode[10]; // _00
	u32 mColor;                 // _2F8
	u32 mCount;                 // _2FC
	s32 mMode;                  // _300, direction handed to each new node
	BOOL mEnabled;              // _304, 2 updates sparks without drawing them
};
STATIC_ASSERT(sizeof(XObjPlugCordNodes) == 0x308);

struct XObjPlugCord {
	s32 mCount;                     // _00
	XObjPlugCordPoint* mPoints;     // _04, one shared buffer of 128
	f32 mSegmentLength;             // _08, rest length for the segments before the plug
	Vec mEnd[3];                    // _0C, the plug end first, then the last point
	const Vec* mEndSource[3];       // _30, followed every frame when set
	f32 _3C;                        // _3C
	f32 _40;                        // _40
	u32 _44;                        // _44
	const f32* mEndHeightSource[3]; // _48, height-only anchors
	u8 _54;                         // _54
	u8 _55[0x58 - 0x55];            // _55
	f32 mWidth;                     // _58
	u32 mColor;                     // _5C
	u32 _60;                        // _60
	u8 mAlpha;                      // _64
	u8 _65[0x68 - 0x65];            // _65
	u32 mFlags;                     // _68
	CVec mPlayerPull;               // _6C, correction at the player end
	s32 mFloorTriangle;             // _7C, map triangle below the plug
	s32 mFloorTrigon;               // _80, map collision group
	f32 mFloorHeight;               // _84, raised when a nearby object supports the plug
	u32 mMode;                      // _88
	XObjPlugCordNodes mNodes;       // _8C
};
STATIC_ASSERT(sizeof(XObjPlugCord) == 0x394);

class XObjPlug : public XObj {
public:
	XObjPlugCord mCord;   // _980
	Vec mPlayerAnchor;    // _D14
	Vec mPlugAnchor;      // _D20
	Vec mPlugTip;         // _D2C
	BOOL mUsePlugAnchors; // _D38, cord endpoints 1 and 2 follow the plug joint
	u32 _D3C;             // _D3C, XActLift's _54 with 0x10000 set
	s32 mLoadState;       // _D40
	u32 _D44;             // _D44
	XObjWireEff mWire;    // _D48

	XObjPlug();

	virtual ~XObjPlug();                        // _08 (weak)
	virtual void Release();                     // _54
	virtual void vf90(u32 id);                  // _90
	virtual void vf94();                        // _94
	virtual void vf98();                        // _98
	virtual BOOL vf9C(const CoordInfo& info);   // _9C
	virtual void vfA4(u32 frames);              // _A4
	virtual void vfB0(Mtx view);                // _B0
	virtual void vfB4(Mtx view);                // _B4
	virtual void vfB8();                        // _B8
	virtual void vfC0();                        // _C0
	virtual void vfDC(BOOL enabled, u32 value); // _DC
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(XObjPlug) == 0x16C0);
#else
STATIC_ASSERT(sizeof(XObjPlug) == 0x16E0);
#endif

// the base of the copter, the blaster, the radar and the ox marks
class XObjAttachment : public XObj {
public:
	HSD_JObj* mParent; // _980, the joint it copies its matrix from
	BOOL mVisible;     // _984, cleared when it's put away

	XObjAttachment();

	virtual ~XObjAttachment();                // _08 (weak)
	virtual void Release();                   // _54
	virtual void vf90(u32 id);                // _90
	virtual void vf94();                      // _94
	virtual void vf98();                      // _98
	virtual void vfAC();                      // _AC
	virtual void vfB0(Mtx view);              // _B0
	virtual void Show();                      // _148
	virtual void Hide();                      // _14C
	virtual void SetParent(HSD_JObj* parent); // _150
};
#if defined(VERSION_JP)
STATIC_ASSERT(sizeof(XObjAttachment) == 0x978);
#else
STATIC_ASSERT(sizeof(XObjAttachment) == 0x988);
#endif

class XObjCopter : public XObjAttachment {
public:
	XObjCopter();

	virtual ~XObjCopter();         // _08 (weak)
	virtual void vfA4(u32 frames); // _A4
};

class XObjPopper : public XObjAttachment {
public:
	XObjPopper();

	virtual ~XObjPopper();         // _08 (weak)
	virtual void vfA4(u32 frames); // _A4
};

class XObjRadar : public XObjAttachment {
public:
	s32 mState;             // _988
	f32 mYaw;               // _98C, NAN until the first aim
	f32 mPitch;             // _990
	u8 _994[0x998 - 0x994]; // _994

	XObjRadar();

	virtual ~XObjRadar();                     // _08 (weak)
	virtual void vf90(u32 id);                // _90
	virtual BOOL vf9C(const CoordInfo& info); // _9C
	virtual void vfA4(u32 frames);            // _A4
};

class XObjOX : public XObjAttachment {
public:
	XObjOX();

	virtual ~XObjOX();             // _08 (weak)
	virtual void vfA4(u32 frames); // _A4
};

extern "C" {
void fn_800D909C(void* plug, Vec* position, Vec* rotation, Vec* scale);
CVec GetPlugCordPointPosition(const XObjPlugCord* cord, s32 index);
void fn_800DA9E0(XObjPlugCord* cord, u32 frames);
f32 fn_800D9B10(XObjPlugCord* cord, Vec* position, f32 radius, f32 height);
BOOL fn_800D9F5C(Vec* position, XObj* object, f32 extraRadius);

// the cord, the scale arguments go unused
void fn_800DA4D0(XObjPlugCord* cord, Mtx view, f32 scaleX, f32 scaleY, f32 scaleZ);
void fn_800DA68C(XObjPlugCord* cord, Mtx view, f32 scaleX, f32 scaleY, f32 scaleZ);
void fn_800DB7A8(XObjPlugCord* cord, BOOL enabled, u32 alpha);
void fn_800DB7D8(XObjPlugCord* cord, u32 index, const Vec* source);
void fn_800DB810(XObjPlugCord* cord, f32 x, f32 y, f32 z);
void fn_800DBA7C(XObjPlugCord* cord, s32 count, f32 x, f32 y, f32 z, f32 segmentLength);
void fn_800DBC98(XObjPlugCordNodes* nodes, XObjPlugCordPoint* points, s32 count);
void fn_800DBDDC(XObjPlugCordNode* node, XObjPlugCordPoint* points, s32 count, f32 value);
void fn_800DC43C(XObjPlugCordNode* node, XObjPlugCordPoint* points, s32 count, f32 time, s32 mode);
}

#endif
