#ifndef _GAME_WII_XOBJCAMERA_H
#define _GAME_WII_XOBJCAMERA_H

#include "types.h"
#include "revolution/mtx.h"
#include "game/wii/ut.h"
#include "game/wii/cobjvec.h"

class XObj;
class CCamera;

// the small scene-camera record the Wii player keeps twice (the eye and the head aim,
// XObjChr _9810/_987C) and each actor once (XObjActor _AB4): the game's init fills it
// with its defaults; the class name and its other members are not recovered. its retail
// ctor (0x800BF9A4) stores CVec vtables at _1C/_58/_68 and the TVec vtable at _48, the
// CVec mTarget's and the CObjVec's (+0xC/+0x1C/+0x2C from _3C)
struct XObjScnCamInitRec {
	u16 m_00;
	s16 mSnap[2]; // _02, fn_800C6CF0's per-axis snap counters
	u16 m_06;
	XObj* m_08;
	XObj* mTargetObject; // _0C, the object the aim tracks when set
	CVec mTarget;        // _10, a fixed aim position; x stays NAN when unused
	CCamera* mCamera;    // _20, the camera the aim falls back to
	f32 mPitch;          // _24, the pitch the aim keeps without a target; NAN when unset
	f32 mYaw;            // _28, the yaw the aim keeps without a target; NAN when unset
	f32 m_2C;
	f32 m_30;
	f32 m_34;
	f32 m_38;
	CObjVec mRotation; // _3C, the aim's rotation: PSMTXRotRad reads .x as the z angle and .y as the y

	XObjScnCamInitRec();
	~XObjScnCamInitRec();
};
STATIC_ASSERT(sizeof(XObjScnCamInitRec) == 0x6C);

class XObjScnCam;

extern "C" {
void fn_800C7764(XObjScnCam* self, CCamera* camera);
// the record's set-up and its per-frame aim (customshadow.cpp)
void fn_800C659C(XObjScnCamInitRec* self, XObj* obj);
void fn_800C6CF0(XObjScnCamInitRec* rec, u32 frames);
}

#endif
