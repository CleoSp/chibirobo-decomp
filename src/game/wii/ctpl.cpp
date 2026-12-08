// the Wii unit between cfile.cpp and csound.cpp (ctpl.cpp by the GameCube file
// it reimplements): CTexObj with its quad draws and the .tpl file CTpl binds once
// it is read in
#include "game/wii/ctpl.h"
#include "game/wii/cfont.h"

void CTexObj::Init(TPLDescriptor* desc, u32 tlutName)
{
	TPLHeader* tex      = desc->textureHeader;
	TPLClutHeader* clut = desc->CLUTHeader;
	mImageData          = tex != NULL ? tex->data : NULL;
	mClutData           = clut != NULL ? clut->data : NULL;
	BOOL mipmap         = tex->minLOD != tex->maxLOD;
	if (mClutData == NULL) {
		Init(tex->data, tex->width, tex->height, (GXTexFmt)tex->format, tex->wrapS, tex->wrapT, mipmap);
	} else {
		Init(tex->data, tex->width, tex->height, (GXTexFmt)tex->format, tex->wrapS, tex->wrapT, mipmap, tlutName);
		GXInitTlutObj(&mTlut, clut->data, (GXTlutFmt)clut->format, clut->numEntries);
	}
	f32 lodBias = tex->LODBias;
	f32 maxLOD  = tex->maxLOD;
	f32 minLOD  = tex->minLOD;
	GXInitTexObjLOD(this, tex->minFilter, tex->magFilter, minLOD, maxLOD, lodBias, GX_FALSE, tex->edgeLODEnable, GX_ANISO_1);
}

void CTexObj::Init(void* image, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXBool mipmap)
{
	mImageData = image;
	GXInitTexObj(this, image, width, height, format, wrapS, wrapT, mipmap);
	InitMatrices();
}

void CTexObj::Init(void* image, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXBool mipmap,
                   u32 tlutName)
{
	mClutData = image;
	GXInitTexObjCI(this, image, width, height, (GXCITexFmt)format, wrapS, wrapT, mipmap, tlutName);
	mTlut.mTlutName = tlutName;
	InitMatrices();
}

void CTexObj::InitMatrices()
{
	mTexMtx.mDirty = FALSE;
	PSMTXIdentity(mTexMtx.mMtx[0]);
	PSMTXIdentity(mTexMtx.mMtx[1]);
	PSMTXIdentity(mTexMtx.mMtx[2]);
	PSMTXIdentity(mTexMtx.mMtx[3]);
}

void CTexObj::LoadTexture(GXTexMapID map)
{
	if (mClutData != NULL) {
		GXLoadTlut(&mTlut, mTlut.mTlutName);
	}
	GXLoadTexObj(this, map);
}

void CTexObj::Load(GXTexMapID map, u32 mtxId, GXTexMtxType mtxType)
{
	LoadTexture(map);
	if (mTexMtx.mDirty) {
		PSMTXConcat(mTexMtx.mMtx[0], mTexMtx.mMtx[1], mTexMtx.mMtx[3]);
		PSMTXConcat(mTexMtx.mMtx[3], mTexMtx.mMtx[2], mTexMtx.mMtx[3]);
		mTexMtx.mDirty = FALSE;
	}
	GXLoadTexMtxImm(mTexMtx.mMtx[3], mtxId, mtxType);
}

u32 CTexObj::Set(const CTexObj& other)
{
	*this = other;
	return GXGetTexObjWidth(&other);
}

u32 CTexObj::SetChar(const char* str, u32 font)
{
	CFont fnt;
	s32 width;
	CTexObj* tex = GetFontGlyphTexture(&fnt, str, font, &width);
	*this        = *tex;
	return width;
}

static void DrawTextureQuad(const Vec& center, const u32* colors, bool lit)
{
	const f32 x[] = { center.x - 1.0f, center.x + 1.0f };
	const f32 y[] = { center.y + 1.0f, center.y - 1.0f };
	GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 4);
	for (u32 i = 0; i < 4; ++i) {
		u8 u = i & 1;
		u8 v = i >> 1;
		GXPosition3f32(x[u], y[v], center.z);
		if (lit)
			GXNormal3s8(0, 0, 1);
		GXColor1u32(colors[i]);
		GXTexCoord2u8(u, v);
	}
	GXEnd();
}

// NONMATCHING: both retails write the four vertices out instead of looping, and Wii retail calls Load where this
// build expands it
void CTexObj::Draw(GXTexMapID map, u32 mtxId, GXTexMtxType mtxType, const Vec* pos, u32 color0, u32 color1, u32 color2, u32 color3)
{
	Load(map, mtxId, mtxType);

	GXVtxAttrFmtList fmt[] = {
		{ GX_VA_POS, GX_POS_XYZ, GX_F32, 0 },
		{ GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0 },
		{ GX_VA_TEX0, GX_TEX_ST, GX_U8, 0 },
		{ GX_VA_NULL, GX_POS_XY, GX_U8, 0 },
	};
	GXVtxDescList desc[] = {
		{ GX_VA_POS, GX_DIRECT },
		{ GX_VA_CLR0, GX_DIRECT },
		{ GX_VA_TEX0, GX_DIRECT },
		{ GX_VA_NULL, GX_NONE },
	};
	GXClearVtxDesc();
	GXSetVtxAttrFmtv(GX_VTXFMT0, fmt);
	GXSetVtxDescv(desc);

	const u32 colors[] = { color0, color1, color2, color3 };
	DrawTextureQuad(*pos, colors, false);
}

// NONMATCHING: both retails write the four vertices out instead of looping and hand GX a static description list,
// and Wii retail calls Load where this build expands it
void CTexObj::DrawLit(GXTexMapID map, u32 mtxId, GXTexMtxType mtxType, const Vec* pos, u32 color0, u32 color1, u32 color2, u32 color3)
{
	Load(map, mtxId, mtxType);

	GXVtxAttrFmtList fmt[] = {
		{ GX_VA_POS, GX_POS_XYZ, GX_F32, 0 }, { GX_VA_NRM, GX_NRM_XYZ, GX_S8, 0 }, { GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0 },
		{ GX_VA_TEX0, GX_TEX_ST, GX_U8, 0 },  { GX_VA_NULL, GX_POS_XY, GX_U8, 0 },
	};
	GXVtxDescList desc[] = {
		{ GX_VA_POS, GX_DIRECT }, { GX_VA_NRM, GX_DIRECT }, { GX_VA_CLR0, GX_DIRECT }, { GX_VA_TEX0, GX_DIRECT }, { GX_VA_NULL, GX_NONE },
	};
	GXClearVtxDesc();
	GXSetVtxAttrFmtv(GX_VTXFMT0, fmt);
	GXSetVtxDescv(desc);

	const u32 colors[] = { color0, color1, color2, color3 };
	DrawTextureQuad(*pos, colors, true);
}

s32 CTpl::ReadAsync(const char* path, u32 offset, u32 size, BOOL fromAram)
{
	return CFile::ReadAsync(path, offset, size, fromAram);
}

s32 CTpl::GetResult()
{
	s32 result = CFile::GetResult();
	if (result == 0) {
		Bind(mBuffer);
	}
	return result;
}

BOOL CTpl::Close()
{
	CFile::Close();
	mPalette = NULL;
	mBound   = FALSE;
	return TRUE;
}

void CTpl::Bind(void* data)
{
	mPalette = (TPLPalette*)data;
	BindPalette(mPalette);
	mBound = TRUE;
}

// TPL offsets are relative to the start of the palette image.
template <typename T>
static inline T* ResolveTplOffset(TPLPalette* palette, T* offset)
{
	return reinterpret_cast<T*>(reinterpret_cast<u8*>(palette) + reinterpret_cast<u32>(offset));
}

// every descriptor's two header offsets become pointers and the pixel/clut
// data offsets inside the headers do the same; the unpacked flags keep a
// shared palette from being converted twice
// NONMATCHING: retail adds the palette after each offset and reads each header through the descriptor again
void CTpl::BindPalette(TPLPalette* palette)
{
	palette->descriptorArray = ResolveTplOffset(palette, palette->descriptorArray);
	for (u32 i = 0; i < palette->numDescriptors; ++i) {
		TPLDescriptor& descriptor = palette->descriptorArray[i];
		if (descriptor.textureHeader != NULL) {
			descriptor.textureHeader = ResolveTplOffset(palette, descriptor.textureHeader);
			TPLHeader& texture       = *descriptor.textureHeader;
			if (!texture.unpacked) {
				texture.data     = ResolveTplOffset(palette, texture.data);
				texture.unpacked = TRUE;
			}
		}
		if (descriptor.CLUTHeader != NULL) {
			descriptor.CLUTHeader = ResolveTplOffset(palette, descriptor.CLUTHeader);
			TPLClutHeader& clut   = *descriptor.CLUTHeader;
			if (!clut.unpacked) {
				clut.data     = ResolveTplOffset(palette, clut.data);
				clut.unpacked = TRUE;
			}
		}
	}
}
