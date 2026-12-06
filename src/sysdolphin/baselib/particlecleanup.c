#include <sysdolphin/particle.h>
#include <sysdolphin/pslist.h>

extern s32 psRemoveParticleAppSRT(HSD_Particle* pp);

/**
 * @note Address: N/A
 * @note Size: 0x114
 */
void psKillGeneratorChild(HSD_Generator* gp)
{
	HSD_Particle* prev = NULL;
	HSD_Particle* pp;
	u16 idnum = gp->idnum;

	pp = _psListGetFirst(gp->linkNo);
	while (pp != NULL) {
		HSD_Particle* next = pp->next;
		if (pp->idnum == idnum && pp->gen != NULL && pp->gen == gp) {
			if (pp->gen != NULL) {
				pp->gen->numChild--;
			}
			if (pp->appsrt != NULL) {
				psRemoveParticleAppSRT(pp);
			}
			psDeletePntJObjwithParticle(pp);
			_psListDelete(pp, prev);
			if (pp->gen != NULL && pp->gen->userfunc != NULL && pp->gen->userfunc->hookDelete != NULL) {
				pp->gen->userfunc->hookDelete(pp);
			}
		} else {
			prev = pp;
		}
		pp = next;
	}
}

/**
 * @note Address: 0x801DE4E8
 * @note Size: 0x8
 */
void psSetUserFunc(HSD_Generator* gp, HSD_PSUserFunc* userfunc)
{
	gp->userfunc = userfunc;
}

/**
 * @note Address: 0x801DE3D4
 * @note Size: 0x114
 */
// psKillGeneratorChild
/*
    stwu     r1, -0x30(r1)
    mflr     r0
    stw      r0, 0x34(r1)
    addi     r11, r1, 0x30
    bl       _savegpr_25
    mr       r28, r3
    li       r31, 0x0
    lhz      r29, 0x1c(r3)
    lbz      r3, 0x19(r3)
    bl       _psListGetFirst
    mr       r30, r3
    b        .L_801DE4C8
.L_801DE404:
    lhz      r0, 0x1e(r30)
    lwz      r25, 0x0(r30)
    cmplw    r0, r29
    bne      .L_801DE4C0
    lwz      r4, 0x8c(r30)
    cmplwi   r4, 0x0
    beq      .L_801DE4C0
    cmplw    r4, r28
    bne      .L_801DE4C0
    cmplwi   r4, 0x0
    beq      .L_801DE43C
    lwz      r3, 0x50(r4)
    subi     r0, r3, 0x1
    stw      r0, 0x50(r4)
.L_801DE43C:
    lwz      r0, 0x90(r30)
    cmplwi   r0, 0x0
    beq      .L_801DE450
    mr       r3, r30
    bl       psRemoveParticleAppSRT
.L_801DE450:
    lwz      r4, 0x4(r30)
    rlwinm.  r0, r4, 0, 16, 16
    beq      .L_801DE480
    lis      r3, psPointJObj@ha
    rlwinm   r26, r4, 22, 27, 29
    addi     r27, r3, psPointJObj@l
    lwzx     r3, r27, r26
    cmplwi   r3, 0x0
    beq      .L_801DE480
    bl       HSD_JObjUnref
    li       r0, 0x0
    stwx     r0, r27, r26
.L_801DE480:
    mr       r3, r30
    mr       r4, r31
    bl       _psListDelete
    lwz      r3, 0x8c(r30)
    cmplwi   r3, 0x0
    beq      .L_801DE4C4
    lwz      r3, 0x58(r3)
    cmplwi   r3, 0x0
    beq      .L_801DE4C4
    lwz      r12, 0x4(r3)
    cmplwi   r12, 0x0
    beq      .L_801DE4C4
    mr       r3, r30
    mtctr    r12
    bctrl
    b        .L_801DE4C4
.L_801DE4C0:
    mr       r31, r30
.L_801DE4C4:
    mr       r30, r25
.L_801DE4C8:
    cmplwi   r30, 0x0
    bne      .L_801DE404
    addi     r11, r1, 0x30
    bl       _restgpr_25
    lwz      r0, 0x34(r1)
    mtlr     r0
    addi     r1, r1, 0x30
    blr
*/
