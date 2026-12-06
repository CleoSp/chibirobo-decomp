#include "Dolphin/OS/OSAlloc.h"
#include "game/cthread.h"
#include "game/arcache.h"

void operator delete(void* object);
extern "C" {
extern void* __vt__7CThread[];
extern void* __vt__10ARPreCache[];
}

/**
 * @note Address: 0x80019480
 * @note Size: 0x8C
 */
BOOL CThread::Create(OSThreadStartFunction entry, void* argument, u32 stackSize, OSPriority priority, u16 attributes)
{
	mStack     = (u8*)OSAllocFromHeap(__OSCurrHeap, stackSize);
	mStackSize = stackSize;
	if (OSCreateThread(&mThread, entry, argument, mStack + mStackSize, mStackSize, priority, attributes)) {
		mStackSize = stackSize;
		return TRUE;
	}
	return FALSE;
}

// todo: weak copy
/**
 * @note Address: 0x8001950C
 * @note Size: 0x48
 */
extern "C" CThread* __dt__7CThreadFv(CThread* thread, s32 flags)
{
	if (thread != NULL) {
		*(void***)((u8*)thread + 0x320) = __vt__7CThread; // _320 vtable
		if ((s16)flags > 0) {
			::operator delete(thread);
		}
	}
	return thread;
}

// todo: weak copy
/**
 * @note Address: 0x80019554
 * @note Size: 0x74
 */
extern "C" ARPreCache* fn_80019554(ARPreCache* cache, s32 flags)
{
	if (cache != NULL) {
		*(void***)((u8*)cache + 0x1E4) = __vt__10ARPreCache; // _1E4 vtable
		cache->mFile[1].CFile::~CFile();
		cache->mFile[0].CFile::~CFile();
		if ((s16)flags > 0) {
			::operator delete(cache);
		}
	}
	return cache;
}
