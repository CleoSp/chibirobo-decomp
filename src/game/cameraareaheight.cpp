#include "game/cmotioncontrolcamera.h"
#include "game/cgame.h"

/**
 * @note Address: 0x8014872C
 * @note Size: 0x3C
 */
void SetAreaCameraHeightIndex(CMotionControlCamera*, s32 heightIndex)
{
	CCameraActionAreaExM* area = static_cast<CCameraActionAreaExM*>(lbl_8025C400.mCameraTable[CAMACTION_AREA]);
	area->SetZoomLevel(heightIndex);
}
