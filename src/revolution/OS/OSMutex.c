#include "Dolphin/os.h"

// The queue macros name the link member, where the GameCube file has two-argument macros of its own.
// Add link to queue at tail.
#define AddTailMutex(queue, mutex, link) \
	do {                                 \
		OSMutex* prev;                   \
                                         \
		prev = (queue)->tail;            \
		if (prev == nullptr)             \
			(queue)->head = (mutex);     \
		else                             \
			prev->link.next = (mutex);   \
		(mutex)->link.prev = prev;       \
		(mutex)->link.next = nullptr;    \
		(queue)->tail      = (mutex);    \
	} while (0)

// Remove head link.
#define RemoveHeadMutex(queue, mutex, link) \
	do {                                    \
		OSMutex* next;                      \
                                            \
		(mutex) = (queue)->head;            \
		next    = (mutex)->link.next;       \
		if (next == nullptr)                \
			(queue)->tail = nullptr;        \
		else                                \
			next->link.prev = nullptr;      \
		(queue)->head = next;               \
	} while (0)

// Remove item.
#define RemoveItemMutex(queue, mutex, link) \
	do {                                    \
		OSMutex* next;                      \
		OSMutex* prev;                      \
                                            \
		next = (mutex)->link.next;          \
		prev = (mutex)->link.prev;          \
                                            \
		if (next == nullptr)                \
			(queue)->tail = prev;           \
		else                                \
			next->link.prev = prev;         \
                                            \
		if (prev == nullptr)                \
			(queue)->head = next;           \
		else                                \
			prev->link.next = next;         \
	} while (0)

/**
 * @note Address: 0x801882D0
 * @note Size: 0x38
 */
void OSInitMutex(OSMutex* mutex)
{
	OSInitThreadQueue(&mutex->queue);
	mutex->thread = nullptr;
	mutex->count  = 0;
}

/**
 * @note Address: 0x80188308
 * @note Size: 0xDC
 */
void OSLockMutex(OSMutex* mutex)
{
	BOOL enabled            = OSDisableInterrupts();
	OSThread* currentThread = OSGetCurrentThread();
	OSThread* ownerThread;

	while (TRUE) {
		ownerThread = mutex->thread;
		if (ownerThread == 0) {
			mutex->thread = currentThread;
			mutex->count++;
			AddTailMutex(&currentThread->queueMutex, mutex, link);
			break;
		} else if (ownerThread == currentThread) {
			mutex->count++;
			break;
		} else {
			currentThread->mutex = mutex;
			__OSPromoteThread(mutex->thread, currentThread->priority);
			OSSleepThread(&mutex->queue);
			currentThread->mutex = nullptr;
		}
	}
	OSRestoreInterrupts(enabled);
}

/**
 * @note Address: 0x801883E4
 * @note Size: 0xC8
 */
void OSUnlockMutex(OSMutex* mutex)
{
	BOOL enabled            = OSDisableInterrupts();
	OSThread* currentThread = OSGetCurrentThread();

	if (mutex->thread == currentThread && --mutex->count == 0) {
		RemoveItemMutex(&currentThread->queueMutex, mutex, link);
		mutex->thread = nullptr;
		if (currentThread->priority < currentThread->base) {
			currentThread->priority = __OSGetEffectivePriority(currentThread);
		}

		OSWakeupThread(&mutex->queue);
	}
	OSRestoreInterrupts(enabled);
}

/**
 * @note Address: 0x801884AC
 * @note Size: 0x6C
 */
void __OSUnlockAllMutex(OSThread* thread)
{
	OSMutex* mutex;

	while (thread->queueMutex.head) {
		RemoveHeadMutex(&thread->queueMutex, mutex, link);
		mutex->count  = 0;
		mutex->thread = nullptr;
		OSWakeupThread(&mutex->queue);
	}
}

/**
 * @note Address: 0x80188518
 * @note Size: 0xBC
 */
BOOL OSTryLockMutex(OSMutex* mutex)
{
	BOOL enabled            = OSDisableInterrupts();
	OSThread* currentThread = OSGetCurrentThread();
	BOOL locked;

	if (mutex->thread == nullptr) {
		mutex->thread = currentThread;
		mutex->count++;
		AddTailMutex(&currentThread->queueMutex, mutex, link);
		locked = TRUE;

	} else if (mutex->thread == currentThread) {
		mutex->count++;
		locked = TRUE;

	} else {
		locked = FALSE;
	}

	OSRestoreInterrupts(enabled);
	return locked;
}

