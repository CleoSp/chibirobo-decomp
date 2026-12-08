#include <cstddef>
#include <dolphin/gx/GXStruct.h>
#include "revolution/gx.h"
#include <dolphin/os.h>

#include "revolution/gx/__gx.h"

inline void __GXSetAmbMat(u32 amState)
{
	if (amState & 0x100) {
		GX_WRITE_XF_REG(10, __GXData->ambColor[0]);
	}

	if (amState & 0x200) {
		GX_WRITE_XF_REG(11, __GXData->ambColor[1]);
	}

	if (amState & 0x400) {
		GX_WRITE_XF_REG(12, __GXData->matColor[0]);
	}

	if (amState & 0x800) {
		GX_WRITE_XF_REG(13, __GXData->matColor[1]);
	}
}

inline void __GXSetLightChan(u32 chState)
{
	u32 d, i, chIndx = 0x100E;

	if (chState & 0x1000000) {
		d = ((__GXData->genMode & 0x70) >> 4);
		GX_WRITE_XF_REG(9, d);
	}

	d = (chState & 0xF000) >> 12;
	i = 0;

	while (d) {
		if (d & 0x1) {
			GX_WRITE_U8(0x10);
			GX_WRITE_U32(chIndx);
			GX_WRITE_U32(__GXData->chanCtrl[i]);
		}

		i++;
		chIndx++;
		d >>= 1;
	}
}

inline void __GXSetTexGen(u32 tgState)
{
	u32 d, i, tgIndx = 0x1040;
	u32 dtgIndx = 0x1050;

	if (tgState & 0x2000000) {
		d = __GXData->genMode & 0xF;
		GX_WRITE_XF_REG(0x3F, d);
	}

	d = (tgState & 0xFF0000) >> 16;
	i = 0;
	while (d) {
		if (d & 0x1) {
			GX_WRITE_U8(0x10);
			GX_WRITE_U32(tgIndx);
			GX_WRITE_U32(__GXData->texGenCtrl[i]);
			GX_WRITE_U8(0x10);
			GX_WRITE_U32(dtgIndx);
			GX_WRITE_U32(__GXData->dualTexGenCtrl[i]);
		}

		dtgIndx++;
		tgIndx++;
		i++;
		d >>= 1;
	}
}

void __GXSetDirtyState(void)
{
	u32 dState = __GXData->dirtyState;

	if (dState & 1) {
		__GXSetSUTexRegs();
	}
	if (dState & 2) {
		__GXUpdateBPMask();
	}
	if (dState & 4) {
		__GXSetGenMode();
	}
	if (dState & 8) {
		__GXSetVCD();
	}
	if (dState & 0x10) {
		__GXSetVAT();
	}
	if (dState & 0x18) {
		__GXCalculateVLim();
	}

	dState &= 0xFFFFFF00;

	if (dState) {
		u32 dStateLocal;

		dStateLocal = dState & 0x00000F00;

		if (dStateLocal) {
			__GXSetAmbMat(dStateLocal);
		}

		dStateLocal = dState & (0x01000000 | 0x0000F000);

		if (dStateLocal) {
			__GXSetLightChan(dStateLocal);
		}

		dStateLocal = dState & (0x02000000 | 0x00FF0000);

		if (dStateLocal) {
			__GXSetTexGen(dStateLocal);
		}

		dStateLocal = dState & 0x04000000;
		if (dStateLocal) {
			__GXSetMatrixIndex(GX_VA_PNMTXIDX);
			__GXSetMatrixIndex(GX_VA_TEX4MTXIDX);
		}

		dStateLocal = dState & 0x10000000;
		if (dStateLocal) {
			__GXSetViewport();
		}

		dStateLocal = dState & 0x8000000;
		if (dStateLocal) {
			__GXSetProjection();
		}

		__GXData->bpSentNot = GX_TRUE;
	}

	__GXData->dirtyState = 0;
}

void GXBegin(GXPrimitive type, GXVtxFmt vtxfmt, u16 nverts)
{
	if (__GXData->dirtyState != 0) {
		__GXSetDirtyState();
	}

	if (*(u32*)&__GXData->vNumNot == 0) { // checks both vNum and bpSentNot
		__GXSendFlushPrim();
	}
	GX_WRITE_U8(vtxfmt | type);
	GX_WRITE_U16(nverts);
}

void __GXSendFlushPrim(void)
{
	u32 i;
	u32 numD = __GXData->vNum * __GXData->vLim;

	GX_WRITE_U8(0x98);
	GX_WRITE_U16(__GXData->vNum);
	for (i = 0; i < numD; i += 4) {
		GX_WRITE_U32(0);
	}
	__GXData->bpSentNot = 1;
}

void GXSetLineWidth(u8 width, GXTexOffset texOffsets)
{
	SET_REG_FIELD(0, __GXData->lpSize, 8, 0, width);
	SET_REG_FIELD(0, __GXData->lpSize, 3, 16, texOffsets);
	GX_WRITE_RAS_REG(__GXData->lpSize);
	__GXData->bpSentNot = 0;
}

void GXSetPointSize(u8 pointSize, GXTexOffset texOffsets)
{
	SET_REG_FIELD(0, __GXData->lpSize, 8, 8, pointSize);
	SET_REG_FIELD(0, __GXData->lpSize, 3, 19, texOffsets);
	GX_WRITE_RAS_REG(__GXData->lpSize);
	__GXData->bpSentNot = 0;
}

void GXEnableTexOffsets(GXTexCoordID coord, u8 line_enable, u8 point_enable)
{
	SET_REG_FIELD(0, __GXData->suTs0[coord], 1, 18, line_enable);
	SET_REG_FIELD(0, __GXData->suTs0[coord], 1, 19, point_enable);
	GX_WRITE_RAS_REG(__GXData->suTs0[coord]);
	__GXData->bpSentNot = 0;
}

void GXSetCullMode(GXCullMode mode)
{
	GXCullMode hwMode;

	// The hardware reverses the front and back bits.
	hwMode = (((u32)mode & 1) << 1) | (((u32)mode >> 1) & 1);

	SET_REG_FIELD(0, __GXData->genMode, 2, 14, hwMode);
	__GXData->dirtyState |= 4;
}

void GXSetCoPlanar(GXBool enable)
{
	u32 reg;

	SET_REG_FIELD(0, __GXData->genMode, 1, 19, enable);
	reg = 0xFE080000;
	GX_WRITE_RAS_REG(reg);
	GX_WRITE_RAS_REG(__GXData->genMode);
	__GXData->bpSentNot = 0;
}

void __GXSetGenMode(void)
{
	GX_WRITE_RAS_REG(__GXData->genMode);
	__GXData->bpSentNot = 0;
}
