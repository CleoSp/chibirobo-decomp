#ifndef _GAME_WII_XOBJEVENT_H
#define _GAME_WII_XOBJEVENT_H

#include "game/wii/cgame.h"
#include "game/wii/xobjchr.h"

inline void XObj::TriggerEvent(s16 useValue, s16 hitValue)
{
	const void* script = GetEventScript();
	if (!IsPlayerBlockingEvents(gGame.GetPlayer()))
		StartOrQueueEventScript(&gGame.mEvt, (u8*)script, this, useValue, hitValue);
}

#endif
