#ifndef REVOLUTION_OS_H
#define REVOLUTION_OS_H

// The Wii register map, OSAlarm and OSFastCast come first: they set the guards of the GameCube headers.
#include "revolution/hw_regs.h"
#include "revolution/os/OSFastCast.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSReset.h"
#include "Dolphin/os.h"
#include "revolution/gx/GXTypes.h"

#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

void OSVReport(const char* msg, va_list list);

// the MEM2 arena, beside the GameCube's MEM1 one
void* OSGetMEM2ArenaHi(void);
void* OSGetMEM2ArenaLo(void);
void OSSetMEM2ArenaLo(void* lo);

void OSFatal(GXColor textColor, GXColor bgColor, const char* msg);

typedef void (*OSStateCallback)(void);
OSStateCallback OSSetPowerCallback(OSStateCallback callback);

#ifdef __cplusplus
}
#endif

#ifndef ASSERTLINE
#ifdef _DEBUG
#define ASSERTLINE(exp, line) (void)((exp) || (OSPanic(__FILE__, line, "Failed assertion " #exp), 0))
#else
#define ASSERTLINE(exp, line) ((void)0)
#endif
#endif

#endif
