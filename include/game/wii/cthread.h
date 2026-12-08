#ifndef _GAME_WII_CTHREAD_H
#define _GAME_WII_CTHREAD_H

// the empty destructors stay in the classes: Wii retail emits them as weak copies outside the classes' own files

#include "Dolphin/OS/OSThread.h"
#include "revolution/mem.h"
extern MEMiHeapHead* gWiiGameHeap;

// retail RTTI gives the Wii CThread the SDK OSThread as its base (the GameCube's holds one as a member)
class CThread : public OSThread {
public:
	CThread()
	    : mStack(NULL)
	{
	}

	u8* mStack;     // _318
	u32 mStackSize; // _31C
	// _320 vtable

	virtual ~CThread() { } // _08
	// inline on the Wii: no caller in retail calls it, they all have the body, and its out-of-line
	// copy (0x800331D4) sits among the weak virtuals of the file that holds gGame
	virtual BOOL Create(OSThreadStartFunction func, void* param, u32 stackSize, OSPriority priority, u16 attr) // _0C
	{
		mStack     = (u8*)MEMAllocFromExpHeapEx(gWiiGameHeap, stackSize, 4);
		mStackSize = stackSize;
		if (OSCreateThread(this, func, param, mStack + stackSize, stackSize, priority, attr)) {
			mStackSize = stackSize;
			return TRUE;
		}
		return FALSE;
	}

	// todo: cleanup, card jobs and the movie all start threads like this
	inline void Start(OSThreadStartFunction entry, void* arg, u8* stack, u32 size)
	{
		mStack     = stack;
		mStackSize = size;
		OSCreateThread(this, entry, arg, stack + size, size, 16, OS_THREAD_ATTR_DETACH);
		OSResumeThread(this);
	}
};

typedef char CThread_size_check[sizeof(CThread) == 0x328 ? 1 : -1];

#endif
