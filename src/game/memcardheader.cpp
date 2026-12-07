#include "game/ccard.h"
#include "game/memcard.h"

static const s32 SAVE_COPY_COUNT = 2;
static const s32 READING_SAVE    = 12;

static inline BOOL ReadFailed(Memcard* card)
{
	card->mCard.Close();
	return TRUE;
}

/**
 * @note Address: 0x80087190
 * @note Size: 0x378
 */
BOOL Memcard::ReadSavePreview(SaveFile* file)
{
	mState         = READING_SAVE;
	SaveData* save = &file->mData;
	for (s32 copy = 0; copy < SAVE_COPY_COUNT; ++copy) {
		mCard.Read(file, sizeof(SaveFile), copy * (s32)sizeof(SaveFile));
		LogResult();
		if (mCard.mResult != CARD_RESULT_READY)
			return ReadFailed(this);
		if (save->mHeader.mSignature != SAVE_SIGNATURE)
			mCard.mResult = CARD_RESULT_FATAL_ERROR;
		LogResult();
		if (mCard.mResult != CARD_RESULT_READY) {
			if (copy == SAVE_COPY_COUNT - 1)
				return ReadFailed(this);
			continue;
		}
		u32 checksum   = 0;
		const u8* data = reinterpret_cast<const u8*>(save);
		for (u32 i = 0; i < sizeof(SaveData); ++i)
			checksum += *data++;
		if (checksum != file->mChecksum)
			mCard.mResult = CARD_RESULT_FATAL_ERROR;
		LogResult();
		if (mCard.mResult != CARD_RESULT_READY) {
			if (copy == SAVE_COPY_COUNT - 1)
				return ReadFailed(this);
			continue;
		}
		if (!IsValidSave(&save->mHeader)) {
			if (copy == SAVE_COPY_COUNT - 1) {
				mCard.mResult = CARD_RESULT_FATAL_ERROR;
				return ReadFailed(this);
			}
			continue;
		}
		break;
	}
	return FALSE;
}
