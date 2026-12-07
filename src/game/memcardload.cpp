#include "game/ccard.h"
#include "game/memcard.h"

static const s32 READING_SAVE = 12;

/**
 * @note Address: 0x80087508
 * @note Size: 0x34C
 */
extern "C" BOOL ReadValidatedSaveIntoCardBuffer(Memcard* card)
{
	card->mState = READING_SAVE;
	// The second copy is for corrupt save data. A card I/O error ends the read.
	for (s32 copy = 0; copy < SAVE_COPY_COUNT; ++copy) {
		if (card->ReadSaveCopy(&card->mFile, copy * (s32)sizeof(SaveFile)) != CARD_RESULT_READY) {
			return card->AbortSaveFile(TRUE);
		}
		SaveData* save = &card->mFile.mData;
		if (!card->mFile.mData.HasValidSignature()) {
			if (copy == SAVE_COPY_COUNT - 1) {
				card->mCard.mResult = CARD_RESULT_FATAL_ERROR;
				return card->AbortSaveFile(TRUE);
			}
			continue;
		}
		u32 checksum = save->CalculateChecksum();
		if (checksum != card->mFile.mChecksum) {
			if (copy == SAVE_COPY_COUNT - 1) {
				card->mCard.mResult = CARD_RESULT_FATAL_ERROR;
				return card->AbortSaveFile(TRUE);
			}
			continue;
		}
		if (!IsValidSave(&save->mHeader)) {
			if (copy == SAVE_COPY_COUNT - 1) {
				card->mCard.mResult = CARD_RESULT_FATAL_ERROR;
				return card->AbortSaveFile(TRUE);
			}
			continue;
		}
		break;
	}
	return FALSE;
}
