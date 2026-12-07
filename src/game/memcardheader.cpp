#include "game/ccard.h"
#include "game/memcard.h"

static const s32 READING_SAVE = 12;

/**
 * @note Address: 0x80087190
 * @note Size: 0x378
 */
BOOL Memcard::ReadSavePreview(SaveFile* file)
{
	mState = READING_SAVE;
	for (s32 copy = 0; copy < SAVE_COPY_COUNT; ++copy) {
		if (ReadSaveCopy(file, copy * (s32)sizeof(SaveFile)) != CARD_RESULT_READY) {
			return AbortSaveFile(FALSE);
		}
		SaveData* save = &file->mData;
		if (!save->HasValidSignature()) {
			mCard.mResult = CARD_RESULT_FATAL_ERROR;
		}
		LogResult();
		if (mCard.mResult != CARD_RESULT_READY) {
			if (copy == SAVE_COPY_COUNT - 1) {
				return AbortSaveFile(FALSE);
			}
			continue;
		}
		u32 checksum = save->CalculateChecksum();
		if (checksum != file->mChecksum) {
			mCard.mResult = CARD_RESULT_FATAL_ERROR;
		}
		LogResult();
		if (mCard.mResult != CARD_RESULT_READY) {
			if (copy == SAVE_COPY_COUNT - 1) {
				return AbortSaveFile(FALSE);
			}
			continue;
		}
		if (!IsValidSave(&save->mHeader)) {
			if (copy == SAVE_COPY_COUNT - 1) {
				mCard.mResult = CARD_RESULT_FATAL_ERROR;
				return AbortSaveFile(FALSE);
			}
			continue;
		}
		break;
	}
	return FALSE;
}
