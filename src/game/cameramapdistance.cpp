#include "game/cmotioncontrolcamera.h"
#include "game/cgame.h"

/**
 * @note Address: 0x801486D8
 * @note Size: 0x54
 */
f32 CMotionControlCamera::GetMapDistance()
{
	CInterfaceCameraAction* map = lbl_8025C400.mCameraTable[CAMACTION_MAP];
	if (mAction == map) {
		return fn_8013A558(static_cast<CCameraActionMap*>(map)) - 4.0f;
	}
	return 1.0f;
}
// fn_801486D8
/*
    stwu     r1, -0x10(r1)
    mflr     r0
    lis      r4, lbl_8025C400@ha
    stw      r0, 0x14(r1)
    lwz      r0, 0x1d0(r3)
    addi     r3, r4, lbl_8025C400@l
    addis    r3, r3, 0xe
    lwz      r3, 0x7e08(r3)
    subf     r0, r0, r3
    cntlzw   r0, r0
    srwi.    r0, r0, 5
    beq      .L_80148718
    bl       fn_8013A558
    lfs      f0, lbl_8065EC70@sda21(r0)
    fsubs    f1, f1, f0
    b        .L_8014871C
.L_80148718:
    lfs      f1, lbl_8065EC74@sda21(r0)
.L_8014871C:
    lwz      r0, 0x14(r1)
    mtlr     r0
    addi     r1, r1, 0x10
    blr
*/
