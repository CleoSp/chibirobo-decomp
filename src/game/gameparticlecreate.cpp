#include "game/cgame.h"
#include "game/cparticle.h"

/**
 * @note Address: 0x800D42F4
 * @note Size: 0x3C
 */
extern "C" HSD_Generator* CreateParticleByBankAndId(CGame* game, u32 bank, u32 id, u8 type, HSD_JObj* joint, BOOL keep)
{
	CParticle* particles = reinterpret_cast<CParticle*>(game->mParticle);
	return particles->Create(id | (bank << 16), type, joint, keep);
}
