#ifndef _GAME_WII_CTPL_H
#define _GAME_WII_CTPL_H

#include "revolution/gx.h"
#include "revolution/mtx.h"
#include "Dolphin/tpl.h"
#include "game/wii/cfile.h"

// The Wii texture stores the pixel and palette addresses from the TPL headers.
class CTlutObj : public GXTlutObj {
public:
	u32 mTlutName; // _0C

	virtual ~CTlutObj() { } // _10 vtable
};
STATIC_ASSERT(sizeof(CTlutObj) == 0x14);

// the texture matrices and the flag that has the last one rebuilt. Copying a CTexObj moves them as one
// block (0x800ABE94), so they are one member; the struct's name is ours
struct CTexObjMtx {
	bool mDirty; // _00
	Mtx mMtx[4]; // _04
};

class CTexObj : public _GXTexObj {
public:
	void* mImageData;   // _20
	void* mClutData;    // _24
	CTlutObj mTlut;     // _28
	CTexObjMtx mTexMtx; // _3C
	// _100 vtable

	virtual ~CTexObj() { }
	void Init(TPLDescriptor* desc, u32 tlutName);
	void Init(void* image, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXBool mipmap);
	void Init(void* image, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXBool mipmap, u32 tlutName);
	void InitMatrices();
	void LoadTexture(GXTexMapID map);
	void Load(GXTexMapID map, u32 mtxId, GXTexMtxType mtxType);
	u32 Set(const CTexObj& other);
	u32 SetChar(const char* str, u32 font); // the font index goes to GetFontGlyphTexture's arg3
	void Draw(GXTexMapID map, u32 mtxId, GXTexMtxType mtxType, const Vec* pos, u32 color0, u32 color1, u32 color2, u32 color3);
	void DrawLit(GXTexMapID map, u32 mtxId, GXTexMtxType mtxType, const Vec* pos, u32 color0, u32 color1, u32 color2, u32 color3);
};
STATIC_ASSERT(sizeof(CTexObj) == 0x104);

// HUD and status textures start two entries earlier in the Japanese palette.
const int StatusTextureOffset = 0;

// a .tpl file, bound once it's read in
class CTpl : public CFile {
public:
	virtual ~CTpl() // _08 (weak), 0x80018224
	{
		mBound   = false;
		mPalette = NULL;
	}
	virtual s32 ReadAsync(const char* path, u32 offset, u32 size, BOOL fromAram); // _14
	virtual s32 GetResult();                                                      // _18
	virtual BOOL Close();                                                         // _20
	void Bind(void* data);                                                        // converts the offsets in a just-loaded palette
	void BindPalette(TPLPalette* pal);

	bool mBound;          // _EC
	TPLPalette* mPalette; // _F0
	CTexObj mTex;         // _F4
};
STATIC_ASSERT(sizeof(CTpl) == 0x1f8);

#endif
