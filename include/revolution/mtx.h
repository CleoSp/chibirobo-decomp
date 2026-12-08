#ifndef _REVOLUTION_MTX_H
#define _REVOLUTION_MTX_H
#ifndef _DOLPHIN_MTX_H
#define _DOLPHIN_MTX_H

#include "types.h"
#include "Dolphin/vec.h"

#define MTXDegToRad(a) ((a) * 0.01745329252f)
#define MTXRowCol(m, r, c) ((m)[(r)][(c)])

#ifdef __cplusplus
extern "C" {
#endif

typedef f32 Mtx[3][4];
typedef f32 Mtx23[2][3];
typedef f32 Mtx33[3][3];
typedef f32 Mtx44[4][4];
typedef f32 (*MtxP)[4];
typedef f32 (*Mtx3P)[3];
typedef const f32 (*CMtxP)[4];
typedef f32 PSQuaternion[4];

typedef struct Quaternion {
	f32 x, y, z, w;
} Quaternion;

void PSMTXIdentity(Mtx mtx);
void PSMTXCopy(const Mtx src, Mtx dest);
void PSMTXConcat(const Mtx A, const Mtx B, Mtx concat);
void PSMTXConcatArray(const Mtx a, const Mtx srcBase, Mtx dstBase, u32 count);

void PSMTXTranspose(const Mtx src, Mtx xPose);
u32 PSMTXInverse(const Mtx src, Mtx inv);
u32 PSMTXInvXpose(const Mtx src, Mtx invX);

void PSMTXRotRad(Mtx mtx, char axis, f32 angle);
void PSMTXRotTrig(Mtx mtx, char axis, f32 sinA, f32 cosA);
void PSMTXRotAxisRad(Mtx mtx, const Vec* axis, f32 angle);

void PSMTXTrans(Mtx mtx, f32 xT, f32 yT, f32 zT);
void PSMTXTransApply(const Mtx src, Mtx dest, f32 xT, f32 yT, f32 zT);

void PSMTXScale(Mtx mtx, f32 xS, f32 yS, f32 zS);
void PSMTXScaleApply(const Mtx src, Mtx dest, f32 xS, f32 yS, f32 zS);
void PSMTXQuat(Mtx mtx, const Quaternion* quat);
void PSMTXReflect(Mtx mtx, const Vec* point, const Vec* normal);

void PSMTXMultVec(const Mtx mtx, const Vec* src, Vec* dst);
void PSMTXMultVecArray(const Mtx mtx, const Vec* in, Vec* out, u32 count);
void PSMTXMultVecSR(const Mtx mtx, const Vec* src, Vec* dst);
void PSMTXMultVecArraySR(const Mtx mtx, const Vec* in, Vec* out, u32 count);

void PSMTX44Identity(Mtx44 m);
void PSMTX44Copy(const Mtx44 src, Mtx44 dst);
void PSMTX44Concat(Mtx44 a, Mtx44 b, Mtx44 out);
void PSMTX44MultVec(const Mtx44 m, const Vec* src, Vec* dst);
u32 C_MTX44Inverse(Mtx44 src, Mtx44 inverse);

void C_MTXIdentity(Mtx mtx);
void C_MTXLookAt(Mtx mtx, const Vec* camPos, const Vec* camUp, const Vec* target);
void C_MTXFrustum(Mtx44 m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f);
void C_MTXPerspective(Mtx44 mtx, f32 fovY, f32 aspect, f32 n, f32 f);
void C_MTXOrtho(Mtx44 mtx, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f);
void C_MTXLightFrustum(Mtx m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 scaleS, f32 scaleT, f32 transS, f32 transT);
void C_MTXLightPerspective(Mtx mtx, f32 fovY, f32 aspect, f32 scaleS, f32 scaleT, f32 transS, f32 transT);
void C_MTXLightOrtho(Mtx mtx, f32 t, f32 b, f32 l, f32 r, f32 scaleS, f32 scaleT, f32 transS, f32 transT);

void C_QUATMtx(Quaternion* quat, const Mtx mtx);
void C_QUATSlerp(const Quaternion* a, const Quaternion* b, Quaternion* out, f32 t);

static inline void MTXSetPosition(Mtx mtx, const Vec* pos)
{
	mtx[0][3] = pos->x;
	mtx[1][3] = pos->y;
	mtx[2][3] = pos->z;
}

#ifdef __cplusplus
}
#endif

#endif
#endif
