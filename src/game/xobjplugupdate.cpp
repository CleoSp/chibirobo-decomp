#include "game/xobjattachment.h"
#include "game/cgame.h"
#include "game/cparticle.h"
#include "game/csound.h"
#include "game/gmath.h"

#include <math.h>

extern "C" {
#include <sysdolphin/random.h>

extern const s32 lbl_8066023C;
extern const s32 lbl_80660240;
extern const s32 lbl_80660244;
extern const s32 lbl_80660248;
extern const Vec lbl_8020A8A0; // loose plug particle rotation
extern Vec lbl_80228CD8;       // loose plug model offset
}

namespace {
const u64 IN_USE        = 1;
const u64 CARRIED       = 0x0400000000000000ULL;
const s32 PLUG_POINT    = 18;
const s32 TIP_POINT     = 19;
const s32 PLUG_RATTLE_A = 0xFB;
const s32 PLUG_RATTLE_B = 0xFC;

inline void RefreshPlugAnchors(XObjPlug* plug, const s32 (&path)[2])
{
	if (!plug->mUsePlugAnchors) {
		fn_800DB7D8(&plug->mCord, 1, &plug->mPlugAnchor);
		fn_800DB7D8(&plug->mCord, 2, &plug->mPlugTip);
		plug->mUsePlugAnchors = TRUE;
	}
	HSD_JObj* joint   = FindJointByPath(plug->mJObj, path, ARRAY_SIZE(path));
	plug->mPlugAnchor = GetJointPosition(joint);
	Vec tipOffset     = { 0.0f, 0.0f, 5.0f };
	PSMTXMultVec(HSD_JObjGetMtxPtr(joint), &tipOffset, &plug->mPlugTip);
}

inline void MoveLoosePlug(XObjPlug* plug)
{
	plug->SetPos(GetPlugCordPointPosition(&plug->mCord, PLUG_POINT), FALSE);
	const CVec tip     = GetPlugCordPointPosition(&plug->mCord, TIP_POINT);
	const CVec base    = GetPlugCordPointPosition(&plug->mCord, PLUG_POINT);
	const f32 dx       = tip.x - base.x;
	const f32 dy       = tip.y - base.y;
	const f32 dz       = tip.z - base.z;
	const f32 yaw      = atan2(dx, dz);
	const f32 tilt     = atan2(sqrtf(dx * dx + dz * dz), sqrtf(dy * dy));
	const Vec rotation = { dy < 0.0f ? HALF_PI - tilt : tilt - HALF_PI, yaw, 0.0f };
	plug->SetRot(rotation, FALSE);

	Vec position = lbl_80228CD8;
	PSMTXMultVec(HSD_JObjGetMtxPtr(plug->mJObj), &position, &position);
	plug->SetPos(position, FALSE);
}

inline void UpdateLoosePlugEffect(XObjPlug* plug, u32 frames)
{
	XObjWireEff& wire = plug->mWire;
	if (wire.mLoosePlugEffect != 0)
		return;

	CGame& game = lbl_8025C400;
	if (wire.mLoosePlugEffectTimer < 0) {
		const Vec scale = { 0.5f, 0.5f, 0.5f };
		((CParticle*)game.mParticle)->CreateSRT(0x1001A, 1, plug->mMoveTranslate, scale, lbl_8020A8A0, FALSE);
		wire.mLoosePlugEffectTimer += 16 + HSD_Randi(10);
	}

	CSound* sound = (CSound*)&game.mSound;
	if (fn_8001E6C8(sound, PLUG_RATTLE_A) != TRUE && fn_8001E6C8(sound, PLUG_RATTLE_B) != TRUE) {
		fn_8001E904(sound, wire.mLoosePlugEffectTimer % 2 == 0 ? PLUG_RATTLE_B : PLUG_RATTLE_A, 255);
	}
	wire.mLoosePlugEffectTimer -= frames;
}
} // namespace

// XObjPlug::vfA4
/**
 * @note Address: 0x800D83CC
 * @note Size: 0xC9C (US)
 */
extern "C" void fn_800D83CC(XObjPlug* plug, u32 frames)
{
	fn_80090ED4(plug, frames);
	if (plug->mStatus.mFlags & IN_USE) {
		fn_800D909C(plug, &plug->mPlayerAnchor, NULL, NULL);
		if (plug->mStatus.mFlags & CARRIED) {
			const s32 path[] = { lbl_8066023C, lbl_80660240 };
			RefreshPlugAnchors(plug, path);
		} else if (plug->_D3C != 0) {
			const s32 path[] = { lbl_80660244, lbl_80660248 };
			RefreshPlugAnchors(plug, path);
		} else if (plug->mUsePlugAnchors == TRUE) {
			fn_800DB7D8(&plug->mCord, 1, NULL);
			fn_800DB7D8(&plug->mCord, 2, NULL);
			plug->mUsePlugAnchors = FALSE;
		}

		const Vec& tint    = plug->mColorStep[1].mValue;
		plug->mCord.mColor = ((u32)tint.x << 24) | ((u32)tint.y << 16) | ((u32)tint.z << 8) | 0xFF;
		plug->mCord._60    = plug->mCord.mColor;
		fn_800DA9E0(&plug->mCord, frames);
	} else {
		plug->vf98();
	}

	plug->mWire.vfA4(frames);
	if ((plug->mStatus.mFlags & IN_USE) && !(plug->mStatus.mFlags & CARRIED) && plug->_D3C == 0) {
		MoveLoosePlug(plug);
		UpdateLoosePlugEffect(plug, frames);
	}
}
