#include "game/xchr.h"
#include "game/gmath.h"
#include <stdlib.h>

/**
 * @note Address: 0x800985B4
 * @note Size: 0x488
 */
extern "C" void fn_800985B4(DrsMenu* menu, s32 focus)
{
	const s16 wheelCostumeItems[8]  = { 25, 33, 32, 24, 34, 31, 30, 26 };
	const s16 scrollCostumeItems[8] = { 24, 32, 34, 25, 26, 30, 31, 33 };
	const s16* inventoryIds         = menu->mMenuType == 3 ? scrollCostumeItems : wheelCostumeItems;
	XObjChr* player                 = menu->mChr;
	for (s32 i = 0; i < (s32)ARRAY_SIZE(menu->mItems); ++i) {
		menu->mItems[i].mAvailable = menu->mMenuType == 2 || fn_800DCD30(player->mParams.mInventory.mItems, inventoryIds[i]) >= 0;
	}

	if (menu->mOpen == 0) {
		menu->_16C      = player->mMoveRotate.y;
		CJointRot& neck = player->mJointRot[1];
		neck.mMode      = 1;
		neck.mTarget    = 0.0f;
		neck.mAngle     = 0.0f;
		CJointRot& head = player->mJointRot[2];
		head.mMode      = 1;
		head.mTarget    = -1.52f;
		head.mAngle     = -1.52f;
	}
	menu->mOpen  = 1;
	menu->mFocus = focus;
	if (menu->mFocus != 0)
		menu->_0C = 1.0f;

	Vec offset = { 0.0f, 8.8f, 0.0f };
	player->vf10C(&offset, &menu->_158, &menu->_15C, NULL, NULL);
	for (s32 i = 0; i < (s32)ARRAY_SIZE(menu->mItems); ++i) {
		menu->mItems[i]._08        = DEG2RAD * (f32)(rand() % 360);
		menu->mItems[i]._0C        = DEG2RAD * (f32)(rand() % 360);
		menu->mItems[i].mIconScale = menu->mFocus != 0 ? 0.3f : 0.5f;
	}
	menu->mCursorIndex     = -1;
	menu->mLabelGlyphCount = 0;
	for (s32 i = 0; i < (s32)ARRAY_SIZE(menu->mLabelGlyphs); ++i) {
		menu->mLabelGlyphs[i].mWobblePhase   = DEG2RAD * (f32)(rand() % 360);
		menu->mLabelGlyphs[i].mRotationPhase = DEG2RAD * (f32)(rand() % 360);
	}
	player->SetAnim(17, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);

	if (menu->mMenuType == 3) {
		if (menu->mQueuedStartItem >= 0) {
			menu->mScrollStart     = menu->mQueuedStartItem;
			menu->mQueuedStartItem = -1;
		} else {
			for (s32 i = 0; i < (s32)ARRAY_SIZE(menu->mItems); ++i) {
				if (menu->mItems[i].mType == player->mSuit) {
					menu->mScrollStart = i - 3;
					if (menu->mScrollStart < 0)
						menu->mScrollStart += 7;
				}
			}
		}
	}
}
