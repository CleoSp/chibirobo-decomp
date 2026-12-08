// The Wii's public GX interface: the GameCube SDK's headers, minus the two FIFO getters the Wii changed.
#ifndef _REVOLUTION_GX_H_
#define _REVOLUTION_GX_H_

// On the Wii both copy the FIFO out and report whether it is set up (retail 0x801A6EA8 writes
// nine words through r3 and returns 0 or 1); the GameCube header declares them as returning the pointer.
// GXReadDrawSync returns the token on the Wii (GXMisc.c), the GameCube header declares it void.
// GXGetFifoPtrs takes a const GXFifoObj* in the Revolution SDK.
#define GXGetCPUFifo __GXGetCPUFifo_dolphin
#define GXGetGPFifo __GXGetGPFifo_dolphin
#define GXReadDrawSync __GXReadDrawSync_dolphin
#define GXGetFifoPtrs __GXGetFifoPtrs_dolphin
#include "revolution/mtx.h"
#ifndef _DOLPHIN_GX_GXSTRUCT_H_
#include "revolution/gx/GXTypes.h"
#endif
#include <dolphin/gx.h>
#undef GXGetCPUFifo
#undef GXGetGPFifo
#undef GXReadDrawSync
#undef GXGetFifoPtrs

#ifdef __cplusplus
extern "C" {
#endif

GXBool GXGetCPUFifo(GXFifoObj* fifo);
GXBool GXGetGPFifo(GXFifoObj* fifo);
u16 GXReadDrawSync(void);
void GXGetFifoPtrs(const GXFifoObj* fifo, void** readPtr, void** writePtr);

void GXInitTexObjUserData(GXTexObj* obj, void* user_data);
void* GXGetTexObjUserData(const GXTexObj* obj);
GXTexWrapMode GXGetTexObjWrapS(const GXTexObj* obj);
GXTexWrapMode GXGetTexObjWrapT(const GXTexObj* obj);

void GXDrawCylinder(u8 numEdges);
void GXDrawSphere(u8 numMajor, u8 numMinor);
void GXDrawCube(void);

#ifdef __cplusplus
}
#endif

#endif
