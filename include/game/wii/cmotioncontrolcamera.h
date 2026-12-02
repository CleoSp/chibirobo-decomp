#ifndef _GAME_WII_CMOTIONCONTROLCAMERA_H
#define _GAME_WII_CMOTIONCONTROLCAMERA_H

#include "game/wii/ccameraaction.h"
#include "game/wii/cameraactionids.h"
#include "game/wii/ccameramemento.h"

// the game's camera and the actions that drive it. class names are RTTI, layouts are from
// __sinit_\game_cpp (0x800332D8), CMotionControlCamera::CMotionControlCamera() (0x80034A54),
// and CCameraActions::CCameraActions() (0x80034ACC)

// what the camera's flags say an action drives, from its GetCameraFlags
enum {
	CAMFLAG_EYE      = 0x1,
	CAMFLAG_INTEREST = 0x2,
	CAMFLAG_DISTANCE = 0x4,
	CAMFLAG_FOV      = 0x8,
	CAMFLAG_ANGLE    = 0x10,
};

class CCameraActionPointer;
class CMotionControlCamera;
extern "C" {
f32 GetAreaCameraFovRatio(CMotionControlCamera* camera);
// clamps a value into [min, max]
f32 fn_8016A81C(f32 value, f32 min, f32 max);
f32 fn_8016A8D4(f32 from, f32 to, f32 t, f32 scale);
// the empty debug-draw hook DrawDebug2d feeds
void fn_8016AA74(const f32* params);
// clamps the screen point into the per-axis limits
Vec fn_8016AA78(Vec in, const f32* limits);
}

BOOL fn_80169658(CMotionControlCamera* camera);
CCameraActionPointer* fn_80169674();

extern "C" {
void SetAreaCameraHeightIndex(CMotionControlCamera* camera, s32 mode);
u32 fn_8016A96C(u8* from, u8* to, f32 t);
}

#endif
