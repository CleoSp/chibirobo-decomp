#ifndef _REL_WII_ANA_H
#define _REL_WII_ANA_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

s32 InitAnas(void);
void UpdateAnas(s32 frames);
void DrawAnas(void);
void ExitAnas(void);

#ifdef __cplusplus
}
#endif

#endif
