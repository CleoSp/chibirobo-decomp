#include "types.h"
#include "revolution/db.h"
#include "Dolphin/os.h"

int DBVerbose;
DBInterface* __DBInterface;

void __DBExceptionDestination(void);

/**
 * @note Address: 0x8017F5B0
 * @note Size: 0x28
 */
void DBInit(void)
{
	__DBInterface                   = OSPhysicalToCached(OS_DBINTERFACE_ADDR);
	__DBInterface->ExceptionDestination = (void (*)())OSCachedToPhysical(__DBExceptionDestination);
	DBVerbose                         = TRUE;
}

/**
 * @note Address: N/A
 * @note Size: ?
 */
void DBIsDebuggerPresent(void)
{
	// UNUSED FUNCTION
}

/**
 * @note Address: 0x8017F5D8
 * @note Size: 0x48
 */
void __DBExceptionDestinationAux(void)
{
	u32* contextAddr = (u32*)0xC0;
	OSContext* context = OSPhysicalToCached(*contextAddr);
	OSReport("DBExceptionDestination\n");
	OSDumpContext(context);
	PPCHalt();
}

/**
 * @note Address: 0x8017F630
 * @note Size: 0x18
 */
BOOL __DBIsExceptionMarked(__OSException exception)
{
	u32 mask = 1 << exception;

	return __DBInterface->exceptionMask & mask;
}

/**
 * @note Address: N/A
 * @note Size: ?
 */
void __DBMarkException(void)
{
	// UNUSED FUNCTION
}

/**
 * @note Address: N/A
 * @note Size: ?
 */
void __DBSetPresent(void)
{
	// UNUSED FUNCTION
}

/**
 * @note Address: 0x8017F648
 * @note Size: 0x50
 */

void DBPrintf(char*, ...)
{
}
