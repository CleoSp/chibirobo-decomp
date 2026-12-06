#ifndef _GAME_EVTEND_H
#define _GAME_EVTEND_H

#include "game/cgame.h"
#include "game/evt.h"
#include "game/inventory.h"
#include "game/msg.h"
#include "game/xchr.h"

// WARP, ABORT and RETURN all finish through this
static void FinishEventScript(CEvt* evt)
{
	evt->mScript = NULL;
	if (evt->mMsg != NULL && evt->mMsgState != 0) {
		evt->mMsgState   = 0;
		evt->mMsg->mIdle = 1;
	}
	Inventory* inventory = &lbl_8025C400.mPlayer->mParams.mInventory;
	inventory->mCompact  = TRUE;
	CompactInventory(inventory);
	evt->mScript = NULL;
}

#endif
