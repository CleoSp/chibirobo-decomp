#include "game/xobjattachment.h"
#include "game/cgame.h"
#include "game/cvec.h"
#include "game/xchr.h"

extern "C" {
void fn_800D7D3C(XObjWireEff* wire);
void fn_800D7DB8(XObjWireEff* wire, s32 animation, s32 effect, u32 color, f32 rate);
extern f32 lbl_8065B28C; // floor used to clamp the cord points
}

namespace {
inline void PinEnds(const XObjPlugCord& cord, XObjPlugCordPoint* points)
{
	const s32 indices[] = { 0, cord.mCount - 2, cord.mCount - 1 };
	for (s32 i = 0; i < 3; ++i) {
		XObjPlugCordPoint& point = points[indices[i]];
		if (const Vec* source = cord.mEndSource[i]) {
			point.mPos.Set(*source);
			if (i == 0)
				point.mTarget.Set(point.mPos);
		} else if (const f32* height = cord.mEndHeightSource[i]) {
			point.mPos.y = *height;
			if (i == 0)
				point.mTarget.y = point.mPos.y;
		}
	}
}

inline void SetWireMode(XObjPlugCord& cord, XObjWireEff* wire)
{
	XObjPlugCordNodes& sparks = cord.mNodes;
	s32 animation             = 0;
	s32 effect                = -1;
	f32 rate                  = 1.0f;
	switch (cord.mMode) {
	case 1:
		sparks.mColor   = 0x00FF00FF;
		sparks.mCount   = 8;
		sparks.mMode    = 1;
		sparks.mEnabled = 1;
		rate            = 0.4f;
		break;
	case 2:
		sparks.mColor   = 0x6400FFFF;
		sparks.mCount   = 8;
		sparks.mMode    = 1;
		sparks.mEnabled = 1;
		break;
	case 3:
		sparks.mColor   = 0xFF0064FF;
		sparks.mCount   = 8;
		sparks.mMode    = -1;
		sparks.mEnabled = 1;
		break;
	case 4:
		sparks.mColor   = 0x000000FF;
		sparks.mCount   = 1;
		sparks.mMode    = -1;
		sparks.mEnabled = 2;
		animation       = -1;
		effect          = 0x52;
		break;
	default:
		sparks.mColor   = 0;
		sparks.mCount   = 0;
		sparks.mMode    = 0;
		sparks.mEnabled = 0;
		break;
	}

	for (s32 i = 0; i < 10; ++i)
		sparks.mNode[i].mState = 0;
	if (sparks.mEnabled)
		fn_800D7DB8(wire, animation, effect, sparks.mColor, rate);
	else
		fn_800D7D3C(wire);
}
} // namespace

/**
 * @note Address: 0x800DA9E0
 * @note Size: 0xDC8 (US)
 */
extern "C" void fn_800DA9E0(XObjPlugCord* cord, u32 frames)
{
	CGame& game               = lbl_8025C400;
	XObjPlugCordPoint* points = cord->mPoints;
	Vec probe                 = GetPlugCordPointPosition(cord, 18);
	probe.y                   = game.mPlayer->mMoveTranslate.y;
	lbl_8065B28C              = fn_800D9B10(cord, &probe, -1.0f, 0.0f);
	Vec anchor;
	fn_800D909C(&game.mPlayer->mPlug, &anchor, NULL, NULL);
	if (lbl_8065B28C > anchor.y)
		lbl_8065B28C = game.mPlayer->_790;

	for (u32 frame = 0; frame < frames; ++frame) {
		const f32 gravity = -0.25f * 0.98f;
		for (s32 i = 0; i < cord->mCount; ++i) {
			if (i < 4)
				points[i].mPos.y += 0.0049f;
			else if (i < 10)
				points[i].mPos.y += gravity * 0.5f;
			else
				points[i].mPos.y += gravity;
		}

		// Reapply the fixed points on both sides of each length constraint pass.
		for (s32 pass = 0; pass < 10; ++pass) {
			PinEnds(*cord, points);
			for (s32 i = 0; i < cord->mCount - 1; ++i) {
				CVec& from              = points[i].mPos;
				CVec& to                = points[i + 1].mPos;
				const CVec direction    = to - from;
				const f32 distance      = PSVECDistance(&to, &from);
				const bool playerPinned = i == 0 && cord->mEndSource[0] != NULL;
				const f32 length        = i == cord->mCount - 2 && !playerPinned ? 5.0f : cord->mSegmentLength;
				CVec correction         = (direction / distance) * (0.7f * (length - distance));
				if (playerPinned) {
					from.Set(*cord->mEndSource[0]);
					to += correction;
					cord->mPlayerPull = correction * -1.0f;
				} else {
					PSVECSubtract(&from, &correction, &from);
					to += correction;
				}
			}
			PinEnds(*cord, points);
		}

		for (s32 i = 0; i < cord->mCount; ++i) {
			const f32 minimumY = 0.2f + lbl_8065B28C;
			if (points[i].mPos.y < minimumY)
				points[i].mPos.y = minimumY - 0.8f * points[i].mSpeed.y;
		}
		if (cord->mFlags & 8) {
			for (s32 i = 0; i < game.mObjectCount; ++i) {
				XObj* object    = game.mObjects[i];
				const u64 flags = object->mStatus.mFlags;
				if (!(flags & 1) || !(flags & 0x10000) || (flags & 0x100000) || object == game.mPlayer)
					continue;
				const f32 dx = object->mMoveTranslate.x - game.mPlayer->mMoveTranslate.x;
				const f32 dz = object->mMoveTranslate.z - game.mPlayer->mMoveTranslate.z;
				if (sqrtf(dx * dx + dz * dz) > 150.0f)
					continue;
				for (s32 j = 0; j < cord->mCount; ++j)
					fn_800D9F5C(&cord->mPoints[j].mPos, object, 0.0f);
			}
		}
		for (s32 i = 0; i < cord->mCount; ++i)
			points[i].mTarget.Set(points[i].mPos);
	}

	XObjPlug& plug         = game.mPlayer->mPlug;
	const u32 previousMode = cord->mMode;
	if (plug._D3C & 0x80000000) {
		cord->mMode = 3;
	} else {
		const u32 outlet = (plug._D3C >> 8) & 0xFF;
		if (outlet <= 2)
			cord->mMode = outlet;
		else if (outlet == 3)
			cord->mMode = 4;
	}
	if (cord->mMode != previousMode)
		SetWireMode(*cord, &plug.mWire);
	fn_800DBC98(&cord->mNodes, cord->mPoints, cord->mCount);
}
