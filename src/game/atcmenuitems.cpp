#include "game/xchr.h"

/**
 * @note Address: 0x80098D9C
 * @note Size: 0x38
 */
u8 AtcMenu::IsItemEquipped(s32 index)
{
	return mChr->GetAttachment() == mItems[index].mType;
}

// Select the highlighted attachment or put the current one away.
/**
 * @note Address: 0x80098DD4
 * @note Size: 0x74
 */
void AtcMenu::ConfirmSelection()
{
	XObjChr* chr = mChr;
	s32 current  = chr->GetAttachment();
	s32 type     = mItems[mCursorIndex].mType;
	if (type == current) {
		if (chr->mAttachment != 0) {
			chr->mAttachmentRequest = 0;
			chr->mAttachmentStep    = 0;
		}
	} else {
		if (type != chr->mAttachment) {
			chr->mAttachmentRequest = type;
			chr->mAttachmentStep    = 0;
		}
	}
}
