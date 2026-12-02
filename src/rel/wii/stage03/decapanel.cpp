#include "game/wii/cgame.h"
#include "game/wii/cpadact.h"
#include "game/wii/ctpl.h"

struct DecaPanelKey {
	f32 mX;
	f32 mY;
	f32 mTextureOffset;
	s32 mSound;
	u8 mChar;
};

// Both cells of the wide clear key share a position, sound and glyph.
static const DecaPanelKey decaPanelKeys[12] = {
	{ -58.0f, -40.0f, 0.6f, 0x2EF, '7' }, { -1.0f, -40.0f, 0.7f, 0x2F0, '8' },  { 56.0f, -40.0f, 0.8f, 0x2F1, '9' },
	{ -58.0f, 17.0f, 0.3f, 0x2EC, '4' },  { -1.0f, 17.0f, 0.4f, 0x2ED, '5' },   { 56.0f, 17.0f, 0.5f, 0x2EE, '6' },
	{ -58.0f, 74.0f, 0.0f, 0x2E9, '1' },  { -1.0f, 74.0f, 0.1f, 0x2EA, '2' },   { 56.0f, 74.0f, 0.2f, 0x2EB, '3' },
	{ -29.0f, 131.0f, 0.0f, 0x2F3, 'C' }, { -29.0f, 131.0f, 0.0f, 0x2F3, 'C' }, { 56.0f, 131.0f, 0.1f * 9.0f, 0x2F2, '0' },
};

class DecaPanel {
public:
	void ClearDigits()
	{
		for (u32 i = 0; i < ARRAY_SIZE(mDigits); ++i) {
			mDigits[i] = ' ';
		}
		mDigitCount = 0;
		mCode       = 0;
	}

	void ResetInput()
	{
		ClearDigits();
		mCursorX                  = 0;
		mCursorY                  = 3;
		mLocked                   = 0;
		mDigitNum                 = 0;
		const DecaPanelKey& clear = decaPanelKeys[mCursorX + mCursorY * 3];
		mCurX = mTargetX = clear.mX;
		mCurY = mTargetY = clear.mY;
	}

	void LoadTextures()
	{
		if (mState != 1 || !mTpl.ReadEx("tpl/stage03.tpl", 0, 0)) {
			return;
		}
		for (u32 i = 0; i < ARRAY_SIZE(mTexs); ++i) {
			mTpl.mTex.Init(&mTpl.mPalette->descriptorArray[i], 0);
			mTexs[i] = mTpl.mTex;
		}
		mState              = 2;
		mActive             = 0;
		gGame.mPointer._110 = NULL;
		mFade               = 0.0f;
	}

	s32 mState;
	CTpl mTpl;
	u32 mActive;
	f32 mFade;
	CTexObj mTexs[5];
	u8 mDigits[6];
	u8 mDigitCount;
	u8 _71F;
	s32 mCode;
	s8 mCursorX;
	s8 mCursorY;
	s8 mLocked;
	s8 mDigitNum;
	f32 mCurX;
	f32 mCurY;
	f32 mTargetX;
	f32 mTargetY;
};

DecaPanel decaPanel;

extern "C" void DecaPanel_Update(DecaPanel* work);
extern s32 gPointerScreenWidth;

static inline CCameraActionScroll2* GetScrollCamera()
{
	return static_cast<CCameraActionScroll2*>(gGame.mCameraActions.mTable[CAMACTION_SCROLL2]);
}

struct SavedObjFlag {
	s32 mId;
	u8 mFlags;
};

struct SavedObjFlagList {
	void Apply(s32 mode);
	void Clear();

	SavedObjFlag mEntries[300];
	s32 mNum;
};
STATIC_ASSERT(sizeof(SavedObjFlagList) == 0x964);

SavedObjFlagList savedObjFlags;

// NONMATCHING: retail's key table has 12-byte entries (x, y, character); DecaPanelKey is 20 bytes here, with
// the texture offset and sound in it, and the zero/one/key offset registers differ.
extern "C" s32 Stage03_Init(s32 arg)
{
	decaPanel.mActive   = 0;
	decaPanel.mState    = 1;
	gGame.mPointer._110 = NULL;
	decaPanel.mFade     = 0.0f;
	decaPanel.ResetInput();
	return 1;
}

// NONMATCHING: LoadTextures uses the GameCube early-return guard instead of retail's switch on mState.
extern "C" s32 Stage03_Update(s32 frames)
{
	static s32 sTimer = 0;
	sTimer += frames;
	if (IsWiiSfxPlaying(&gGame.mSound, 0xFF000E)) {
		SetGameSfxPitch(&gGame.mSound, 0xFF000E, (s16)(5.0f * (f32)sin(0.017453292f * sTimer)), 0.0f);
	}
	if (IsWiiSfxPlaying(&gGame.mSound, 0xFF000F)) {
		SetGameSfxPitch(&gGame.mSound, 0xFF000F, (s16)(5.0f * (f32)sin(0.017453292f * sTimer)), 0.0f);
	}
	if (gGame.mEvt.mData.mScript == NULL && rand() % 5000 < 10) {
		switch (rand() % 4) {
		case 0:
			PlayWiiSoundEffect(&gGame.mSound, 0x2E5, 1.0f, 0.0f);
			break;
		case 1:
			PlayWiiSoundEffect(&gGame.mSound, 0x2E6, 1.0f, 0.0f);
			break;
		case 2:
			PlayWiiSoundEffect(&gGame.mSound, 0x2E7, 1.0f, 0.0f);
			break;
		case 3:
			PlayWiiSoundEffect(&gGame.mSound, 0x2E8, 1.0f, 0.0f);
			break;
		}
	}
	decaPanel.LoadTextures();
	return 1;
}

extern "C" s32 Stage03_DrawHud(s32 arg)
{
	DecaPanel_Update(&decaPanel);
	return 1;
}

extern "C" s32 Stage03_Exit(s32 arg)
{
	decaPanel.mState = 0;
	decaPanel.mTpl.Close();
	return 1;
}

extern "C" s32 Stage03_CmdNop(s32 cmd, s32 count, s32* args)
{
	return 0;
}

extern "C" s32 Stage03_CmdAddObjFlagList(s32 cmd, s32 count, s32* args)
{
	for (s32 i = 0; i < count; i++) {
		GetScrollCamera()->AddHideObj(args[i]);
	}
	return 0;
}

extern "C" s32 Stage03_CmdClearObjFlagList(s32 cmd, s32 count, s32* args)
{
	GetScrollCamera()->ClearHideList();
	return 0;
}

void SavedObjFlagList::Apply(s32 mode)
{
	if (mNum <= 0) {
		return;
	}
	for (s32 i = 0; i < mNum; i++) {
		if (mEntries[i].mId == -1) {
			break;
		}
		XObj* obj = FindObj(mEntries[i].mId);
		if (obj != NULL) {
			if (mode != 0) {
				if (mEntries[i].mFlags & 1) {
					obj->mStatus.mFlags |= 0x10000ULL;
				}
			} else {
				obj->mStatus.mFlags &= ~0x10000ULL;
			}
		}
	}
}

inline void SavedObjFlagList::Clear()
{
	mNum = 0;
	for (s32 i = 0; i < 300; i++) {
		mEntries[i].mId    = -1;
		mEntries[i].mFlags = 0;
	}
}

extern "C" s32 CmdClearSavedObjFlags(s32 cmd, s32 count, s32* args)
{
	savedObjFlags.Clear();
	return 0;
}

extern "C" s32 CmdSaveObjFlag(s32 cmd, s32 count, s32* args)
{
	s32 id = args[0];
	if (savedObjFlags.mNum < 300) {
		savedObjFlags.mEntries[savedObjFlags.mNum].mId = id;
		XObj* obj                                      = FindObj(savedObjFlags.mEntries[savedObjFlags.mNum].mId);
		if (obj != NULL && (obj->mStatus.mFlags & 1)) {
			if (obj->mStatus.mFlags & 0x10000ULL) {
				savedObjFlags.mEntries[savedObjFlags.mNum].mFlags |= 1;
			}
			savedObjFlags.mNum++;
		}
	}
	return 0;
}

extern "C" s32 CmdApplySavedObjFlags(s32 cmd, s32 count, s32* args)
{
	if (args[0] != 0) {
		savedObjFlags.Apply(1);
	} else {
		savedObjFlags.Apply(0);
	}
	return 0;
}

// NONMATCHING: retail's key table has 12-byte entries (x, y, character); DecaPanelKey is 20 bytes here, with
// the texture offset and sound in it, so the index arithmetic differs.
extern "C" s32 CmdOpenDecaPanel(s32 cmd, s32 count, s32* args)
{
	decaPanel.ResetInput();
	decaPanel.mActive = 1;
	gGame.SetStatusFlags(2);
	StopWiiSfx(&gGame.mSound, 0x2F6, 0.0f);
	gGame.mPointer._110 = &decaPanel.mTexs[3];
	return 0;
}

extern "C" s32 CmdCloseDecaPanel(s32 cmd, s32 count, s32* args)
{
	decaPanel.mActive = 0;
	gGame.ClearStatusFlags(2);
	gGame.mPointer._110 = NULL;
	return 0;
}

extern "C" s32 CmdIsDecaPanelOpen(s32 cmd, s32 count, s32* args)
{
	return decaPanel.mActive;
}

extern "C" s32 CmdGetDecaPassword(s32 cmd, s32 count, s32* args)
{
	return decaPanel.mCode;
}

static f32 decaPanelDigitPos[6][2] = {
	{ -68.0f, -115.0f }, { -41.0f, -115.0f }, { -14.0f, -115.0f }, { 13.0f, -115.0f }, { 40.0f, -115.0f }, { 67.0f, -115.0f },
};

static s32 decaPanelDigitCells[10] = { 9, 0, 1, 2, 3, 4, 5, 6, 7, 8 };

static inline u32 FadeColor(f32 fade)
{
	return (u32)(255.0f * fade) | 0xFFFFFF00;
}

// NONMATCHING: retail splits the 12-byte key table, key sound table, and a copied .rodata key sprite array,
// whereas this source folds them into the 20-byte DecaPanelKey table like the GameCube code.
extern "C" void DecaPanel_Update(DecaPanel* work)
{
	CTexObj* tex;
	if (work->mState != 2) {
		return;
	}
	if ((work->mActive & 1) && !(work->mActive & 2)) {
		work->mActive |= 2;
		PlayWiiSoundEffect(&gGame.mSound, 0x2F6, 1.0f, 0.0f);
	}
	u32 frames = 2;
	if (work->mActive) {
		if (work->mFade < 1.0f && (work->mFade += (1.0f / (0.2f * gRefreshRate)) * frames) > 1.0f) {
			work->mFade = 1.0f;
		}
	} else if (work->mFade > 0.0f && (work->mFade -= (1.0f / (0.2f * gRefreshRate)) * frames) < 0.0f) {
		work->mFade = 0.0f;
	}

	if (work->mFade >= 1.0f) {
		if (work->mLocked) {
			if (!(gWiiPads[0].mButton & 0x0001000000000010ULL)) {
				work->mLocked = 0;
			}
		} else {
			work->mLocked = 0;
			if (gWiiPointer.mPointerValid) {
				work->mDigitNum = 0;
				for (s32 i = 0; i < ARRAY_SIZE(decaPanelKeys); i++) {
					f32 height = 44.28f;
					f32 half   = (i == 9 || i == 10) ? 88.56f : 44.28f;
					f32 x      = 0.9f * decaPanelKeys[i].mX + gPointerScreenWidth / 2;
					f32 y      = 0.9f * decaPanelKeys[i].mY + 200.0f;
					f32 minX   = x - half * 0.5f;
					f32 maxX   = x + half * 0.5f;
					f32 minY   = y - height * 0.5f;
					f32 maxY   = y + height * 0.5f;
					if (gWiiPointer.mPointer.x >= minX && gWiiPointer.mPointer.x <= maxX && gWiiPointer.mPointer.y >= minY
					    && gWiiPointer.mPointer.y <= maxY) {
						work->mDigitNum = 1;
						work->mCursorY  = i / 3;
						work->mCursorX  = i % 3;
						break;
					}
				}
			}
		}
		if (gWiiPointer.Check(1) && work->mDigitNum) {
			work->mLocked           = 1;
			const DecaPanelKey& key = decaPanelKeys[work->mCursorX + work->mCursorY * 3];
			PlayWiiSoundEffect(&gGame.mSound, key.mSound, 1.0f, 0.0f);
			if (key.mChar == 'C') {
				work->ClearDigits();
			} else {
				if (work->mDigitCount < 6) {
					if (work->mDigitCount != 0) {
						for (u32 i = 1; i < ARRAY_SIZE(work->mDigits); ++i) {
							work->mDigits[i - 1] = work->mDigits[i];
						}
					}
					work->mDigits[5] = key.mChar;
					work->mDigitCount++;
				}
				if (work->mDigitCount >= 6) {
					work->mCode = 0;
					for (s32 i = 0; i < 6; i++) {
						if (work->mDigits[i] != ' ') {
							work->mCode = work->mCode * 10 + (work->mDigits[i] - '0');
						}
					}
					work->mActive = 0;
					gGame.ClearStatusFlags(2);
					gGame.mPointer._110 = NULL;
				}
			}
		}
		if (gWiiPointer.Check(2)) {
			work->mCode   = -1;
			work->mActive = 0;
			gGame.ClearStatusFlags(2);
			gGame.mPointer._110 = NULL;
		}
	}

	if (work->mFade > 0.0f) {
		gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
		gGame.mGs.mCurTevStage->SetMode((GXTevMode)0);
		const DecaPanelKey& selected = decaPanelKeys[work->mCursorX + work->mCursorY * 3];
		work->mTargetX               = selected.mX;
		work->mTargetY               = selected.mY;
		work->mCurX += 0.8f * (work->mTargetX - work->mCurX);
		work->mCurY += 0.8f * (work->mTargetY - work->mCurY);

		tex       = &work->mTexs[0];
		f32 cx    = gPointerScreenWidth / 2;
		f32 w     = 0.9f * GXGetTexObjWidth(tex);
		f32 h     = 0.9f * GXGetTexObjHeight(tex);
		u32 color = FadeColor(work->mFade);
		DrawGsTexturedQuad(&gGame.mGs, tex, color, color, color, color, cx, 200.0f, 0.0f, w, h, 0.0f, 0.0f, 0.0f);

		f32 keyW  = 0.9f * (GXGetTexObjWidth(&work->mTexs[1]) / 10);
		f32 keyH  = 0.9f * GXGetTexObjHeight(&work->mTexs[1]);
		f32 wideW = 0.9f * GXGetTexObjWidth(&work->mTexs[2]);
		f32 wideH = 0.9f * GXGetTexObjHeight(&work->mTexs[2]);
		for (s32 i = 0; i < ARRAY_SIZE(decaPanelKeys); i++) {
			const DecaPanelKey& key = decaPanelKeys[i];
			if (work->mLocked && selected.mChar == key.mChar) {
				continue;
			}
			bool clear = key.mChar == 'C';
			tex        = &work->mTexs[clear ? 2 : 1];
			PSMTXScale(tex->mTexMtx.mMtx[2], clear ? 1.0f : 0.1f, 1.0f, 1.0f);
			PSMTXTrans(tex->mTexMtx.mMtx[0], key.mTextureOffset, 0.0f, 0.0f);
			tex->mTexMtx.mDirty = TRUE;
			f32 x               = 0.9f * key.mX;
			u32 intensity       = selected.mChar == key.mChar && work->mDigitNum ? 0xFF : 0xC8;
			u32 color           = (u32)(255.0f * work->mFade) | (intensity << 24) | (intensity << 16) | (intensity << 8);
			f32 y               = 0.9f * key.mY;
			DrawGsTexturedQuad(&gGame.mGs, tex, color, color, color, color, cx + x, 200.0f + y, 0.0f, clear ? wideW : keyW,
			                   clear ? wideH : keyH, 0.0f, 0.0f, 0.0f);
		}

		tex = &work->mTexs[4];
		PSMTXScale(tex->mTexMtx.mMtx[2], 0.1f, 1.0f, 1.0f);
		tex->mTexMtx.mDirty = TRUE;
		keyW                = 0.9f * (GXGetTexObjWidth(tex) / 10);
		keyH                = 0.9f * GXGetTexObjHeight(tex);
		for (s32 i = 0; i < 6; i++) {
			u8 ch = work->mDigits[i];
			if (ch != ' ') {
				PSMTXTrans(tex->mTexMtx.mMtx[0], 0.1f * decaPanelDigitCells[ch - '0'], 0.0f, 0.0f);
				tex->mTexMtx.mDirty = TRUE;
				f32 x               = 0.9f * decaPanelDigitPos[i][0];
				f32 y               = 0.9f * decaPanelDigitPos[i][1];
				u32 color           = FadeColor(work->mFade);
				DrawGsTexturedQuad(&gGame.mGs, tex, color, color, color, color, cx + x, 200.0f + y, 0.0f, keyW, keyH, 0.0f, 0.0f, 0.0f);
			}
		}

		gGame.mGs.mCurTevStage->SetMode((GXTevMode)4);
	}
}
