#include "game/hsd_jobj.h"
#include "game/ccamera.h"
#include "game/cgame.h"
#include "game/cgs.h"
#include "game/gmath.h"

extern "C" void PSMTXMultVecArray(const Mtx matrix, const Vec* source, Vec* dest, u32 count);

static inline void DrawRingStrip(Mtx transform, u32 color, Vec* vertices, bool separate)
{
	PSMTXMultVecArray(transform, vertices, vertices, 50);
	CGs* gs = (CGs*)lbl_8025C400.mGs;
	if (separate) {
		for (s32 i = 0; i < 48; i += 2)
			fn_80198D08(gs, GX_TRIANGLESTRIP, gs->mCamera->mViewMtx, &vertices[i], color, 4);
	} else {
		fn_80198D08(gs, GX_TRIANGLESTRIP, gs->mCamera->mViewMtx, vertices, color, 50);
	}
}

static inline void BuildRingStrip(Vec* vertices, f32 firstRadius, f32 firstZ, f32 secondRadius, f32 secondZ)
{
	for (s32 i = 0; i < 25; i++) {
		f32 angle             = (TWO_PI / 24.0f) * i;
		vertices[2 * i + 1].x = -(secondRadius * (f32)sin(angle));
		vertices[2 * i + 1].y = secondRadius * (f32)cos(angle);
		vertices[2 * i + 1].z = secondZ;
		vertices[2 * i].x     = -(firstRadius * (f32)sin(angle));
		vertices[2 * i].y     = firstRadius * (f32)cos(angle);
		vertices[2 * i].z     = firstZ;
	}
}

/**
 * @note Address: 0x800983D8 (GGTJ01_01)
 * @note Size: 0x3D4
 */
extern "C" void DrawMenuRing(Mtx transform, f32 firstRadius, f32 secondRadius, u32 color, BOOL separate)
{
	Vec vertices[50];
	BuildRingStrip(vertices, firstRadius, 10.0f, secondRadius, 10.0f);
	DrawRingStrip(transform, color, vertices, false);
	BuildRingStrip(vertices, firstRadius, 0.0f, firstRadius, 10.0f);
	DrawRingStrip(transform, color, vertices, separate != FALSE);
	BuildRingStrip(vertices, secondRadius, 10.0f, secondRadius, 0.0f);
	DrawRingStrip(transform, color, vertices, separate != FALSE);
}
