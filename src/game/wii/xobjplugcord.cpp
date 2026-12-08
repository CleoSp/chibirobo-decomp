#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h" // the Wii MSL's out-of-line __fpclassifyf
#include "game/wii/xobjattachment.h"
#include "game/wii/cgame.h"
#include "game/wii/cgs.h"
#include "game/wii/title.h"
#include "game/wii/xobj.h"
#include "game/wii/mapfloorhit.h"
#include "game/gmath.h"
#include "game/wii/cvec.h"
#include "game/wii/xobjchr.h"
#include "nw4r/math/math_arithmetic.h"
#include <math.h>

// the Wii build keeps the whole cord implementation in one unit: the nodes, the cord
// and the collision scans share one literal pool (retail 0x805A5390 on)

extern "C" {
// the Wii's stand-alone object-push pass, the GameCube had it inside UpdatePlugCordSimulation
void PushPlugCordPointsFromObjects(XObjPlugCord* cord);
}

/**
 * @note Address: 0x80110C2C
 * @note Size: 0x1C4
 */
// NONMATCHING: retail has a block per direction (Normalize at 0x80110D0C and 0x80110DC4), as GameCube
// retail does (0x800DC534, 0x800DC600)
extern "C" void StartPlugCordNode(XObjPlugCordNode* node, XObjPlugCordPoint* points, s32 count, f32 time, s32 mode)
{
	node->mMode = mode;
	if (mode != 1 && mode != -1)
		return;

	const s32 index = mode == 1 ? count - 2 : 0;
	const s32 next  = index - mode;
	node->mIndex    = index;
	node->mPos      = points[index].mPos;
	node->mStep.Start(0.5f, 0.2f, time);
	node->mDir = points[next].mPos - points[index].mPos;
	node->mDir.Normalize();
	node->mState    = 1;
	node->mDistance = 0.0f;
}

/**
 * @note Address: 0x80110DF0
 * @note Size: 0x600
 */
// NONMATCHING: retail switches on the mode with a block per direction, and its backward spark sets
// up a segment past point 0 before it stops; only the idle node's position, direction and distance
// differ (StartPlugCordNode sets them again)
extern "C" void UpdatePlugCordSpark(XObjPlugCordNode* node, XObjPlugCordPoint* points, s32 count, f32)
{
	if (!node->mState || (node->mMode != 1 && node->mMode != -1))
		return;

	const bool backward = node->mMode == 1;
	const s32 direction = backward ? -1 : 1;
	const s32 next      = node->mIndex + direction;
	node->mDir          = points[next].mPos - points[node->mIndex].mPos;
	node->mDir.Normalize();
	node->mPos         = points[node->mIndex].mPos + node->mDir * node->mDistance;
	const f32 distance = PSVECDistance(&node->mPos, &points[next].mPos);
	const f32 step     = node->mStep.Get();
	if (distance > step) {
		node->mPos += node->mDir * step;
		node->mDistance += step;
	} else {
		node->mIndex = next;
		if (backward && next == 0) {
			node->mState    = 0;
			node->mPos      = points[0].mPos;
			node->mDistance = 0.0f;
			node->mStep.Step(1.0f);
			return;
		}
		if (!backward && next == count - 2)
			node->mState = 0;
		node->mDir = points[next + direction].mPos - points[next].mPos;
		node->mDir.Normalize();
		node->mDistance = step - distance;
		node->mPos      = points[next].mPos + node->mDir * node->mDistance;
		node->mStep.Step(1.0f);
	}
	if (backward && node->mIndex == 1 && PSVECDistance(&node->mPos, &points[0].mPos) > PSVECDistance(&points[1].mPos, &points[0].mPos))
		node->mState = 0;
}

/**
 * @note Address: 0x801113F0
 * @note Size: 0x144
 */
// NONMATCHING: retail compares the spark index signed
extern "C" void UpdatePlugCordNodes(XObjPlugCordNodes* nodes, XObjPlugCordPoint* points, s32 count, u32)
{
	if (nodes->mEnabled) {
		// no bounds test on mCount: neither retail has one (R24J01 0x8011142C, GGTE01 0x800DBCD0)
		if (nodes->mNode[nodes->mCount - 1].mState == 0) {
			for (u32 i = 0; i < nodes->mCount; ++i) {
				if (nodes->mNode[i].mState == 0) {
					StartPlugCordNode(&nodes->mNode[i], points, count, 20.0f, nodes->mMode);
					break;
				}
			}
		}
	} else {
		for (u32 i = 0; i < ARRAY_SIZE(nodes->mNode); ++i)
			nodes->mNode[i].mState = 0;
	}

	for (u32 i = 0; i < ARRAY_SIZE(nodes->mNode); ++i) {
		if (nodes->mNode[i].mState == 1) {
			UpdatePlugCordSpark(&nodes->mNode[i], points, count, 0.0f);
		}
	}
	// the GameCube calls the plug's XObjWireEff through XObj::SetPos, the Wii the wire
	// object embedded in the player
	if (nodes->mNode[0].mState == 1) {
		gGame.GetPlayer()->mPlug.mWire.SetPos(nodes->mNode[0].mPos);
	}
}

// draws the spark nodes, each one half as bright as the one before; the Wii caller sets the
// GX state up itself, so this takes the node block where the GameCube took the cord
/**
 * @note Address: 0x80111534
 * @note Size: 0x190
 */
// NONMATCHING: retail builds the scale and rotation as CVec temporaries (0x8011157C) and calls this from DrawPlugCordNodes
// (0x801129FC), as GameCube retail builds them (0x800DA5C4)
extern "C" void DrawPlugCordSparks(XObjPlugCordNodes* nodes, Mtx view, f32 scaleX, f32 scaleY, f32 scaleZ)
{
	Mtx combined;
	Mtx local;
	if (nodes->mEnabled == 1) {
		XObjPlugCordNode* node = nodes->mNode;
		for (s32 i = 0; i < nodes->mCount; i++, node++) {
			if (node->mState != 0) {
				Vec rotation = { 0.0f, 0.0f, 0.0f };
				Vec scale    = { 0.7f, 0.7f, 0.7f };
				HSD_MtxSRT(local, &scale, &rotation, &node->mPos);
				PSMTXConcat(view, local, combined);
				DrawGsSphereWithMatrix(&gGame.mGs, combined, (nodes->mColor & 0xFFFFFF00) | (s32)(300.0 / pow(2.0, i)), 8, 8);
			}
		}
	}
}

/**
 * @note Address: 0x801116C4
 * @note Size: 0x13C
 */
// NONMATCHING: retail schedules the flags store as for three steps on the word (clear, set 1, clear 8)
// and stores _60 before mColor (0x801117BC), as GameCube retail does (0x800DBB70)
extern "C" void InitPlugCord(XObjPlugCord* cord, s32 count, f32 x, f32 y, f32 z, f32 speed)
{
	cord->mCount = count;
	static XObjPlugCordPoint points[128];
	cord->mPoints = points;
	ResetPlugCordPoints(cord, x, y, z);
	cord->mSpeed        = speed;
	cord->mEndSource[0] = NULL;
	cord->mEndSource[1] = NULL;
	cord->mEndSource[2] = NULL;
	cord->_3C           = 0.0f;
	cord->_40           = 0.0f;
	cord->mEndHeight[0] = NULL;
	cord->mEndHeight[1] = NULL;
	cord->_54           = 6;
	cord->mWidth        = 0.2f;
	cord->mColor        = 255;
	cord->_60           = 255;
	cord->mAlpha        = 0;
	cord->mFlags        = 1;
}

XObjPlugCordPoint::XObjPlugCordPoint()
{
}

XObjPlugCordPoint::~XObjPlugCordPoint()
{
}

// coils the cord up around a point
/**
 * @note Address: 0x80111874
 * @note Size: 0x268
 */
// NONMATCHING: retail builds the coil point and the zero speed as CVec temporaries (__vt__4CVec at
// 0x801118C4), as GameCube retail does (0x800DB864)
extern "C" void ResetPlugCordPoints(XObjPlugCord* cord, f32 x, f32 y, f32 z)
{
	Vec center = { x, y, z };
	for (s32 i = 0; i < cord->mCount; ++i) {
		f32 angle                = (3.1415f * i) / 8.0f;
		f32 sine                 = (f32)sin(angle);
		f32 cosine               = (f32)cos(angle);
		XObjPlugCordPoint& point = cord->mPoints[i];
		point.mPos.Set(5.0f * cosine, -10.0f, 5.0f * sine);
		point.mPos += center;
		point.mTarget = point.mPos;
		point.mSpeed.Set(0.0f, 0.0f, 0.0f);
	}
	cord->mEnd[0]       = center;
	cord->mEnd[1]       = cord->mPoints[cord->mCount - 1].mPos;
	cord->mMode         = 0;
	cord->mNodes.mColor = 0;
	cord->mNodes.mMode  = 0;
	cord->mNodes.mCount = 0;
	for (u32 i = 0; i < ARRAY_SIZE(cord->mNodes.mNode); ++i)
		cord->mNodes.mNode[i].mState = 0;
	cord->mNodes.mEnabled = 0;
}

// ties one cord end to a position
/**
 * @note Address: 0x80111ADC
 * @note Size: 0x38
 */
extern "C" void SetPlugCordEndpointSource(XObjPlugCord* cord, u32 index, const Vec* source)
{
	cord->mEndSource[index] = source;
	if (source != NULL) {
		cord->mEnd[index].x = source->x;
		cord->mEnd[index].y = source->y;
		cord->mEnd[index].z = source->z;
	}
}

/**
 * @note Address: 0x80111B14
 * @note Size: 0x30
 */
extern "C" void SetPlugCordAlphaMode(XObjPlugCord* cord, BOOL enabled, u8 alpha)
{
	if (enabled) {
		cord->mFlags |= 6;
		cord->mAlpha = alpha;
	} else {
		cord->mFlags &= ~6;
		cord->mAlpha = alpha;
	}
}

static inline void PinTail(XObjPlugCord* cord, XObjPlugCordPoint* points, s32 end)
{
	XObjPlugCordPoint& point = points[cord->mCount - 3 + end];
	if (cord->mEndSource[end])
		point.mPos.Set(*cord->mEndSource[end]);
	else if (cord->mEndHeight[end])
		point.mPos.y = *cord->mEndHeight[end];
}
static inline void PinCordEnds(XObjPlugCord* cord, XObjPlugCordPoint* points)
{
	if (cord->mEndSource[0]) {
		points[0].mPos.Set(*cord->mEndSource[0]);
		points[0].mTarget = points[0].mPos;
	} else if (cord->mEndHeight[0]) {
		points[0].mPos.y = points[0].mTarget.y = *cord->mEndHeight[0];
	}
	PinTail(cord, points, 1);
	PinTail(cord, points, 2);
}

static inline void ResetSparks(XObjPlugCordNodes& nodes, u32 color, s32 mode, s32 count, s32 enabled)
{
	nodes.mColor = color;
	nodes.mMode  = mode;
	nodes.mCount = count;
	for (u32 i = 0; i < ARRAY_SIZE(nodes.mNode); ++i)
		nodes.mNode[i].mState = 0;
	nodes.mEnabled = enabled;
}

// NONMATCHING: retail hoists `frames` into a callee-saved register and guards the outer loop
// with an upfront `if (frames == 0)` before the bottom `cmplw` check, and PinCordEnds' tail
// indices are recomputed as (mCount - n) * 0x30 with mulli each time; the compiler folds them
// into a pointer chain here, which shifts register allocation across the function. Retail also keeps the floor,
// gravity and the segment delta in statics and relaxes each segment case on its own, as the GameCube retail does
/**
 * @note Address: 0x80111B44
 * @note Size: 0xBBC
 */
extern "C" void UpdatePlugCordSimulation(XObjPlugCord* cord, u32 frames)
{
	XObjPlugCordPoint* points = cord->mPoints;
	Vec probe                 = GetPlugCordPointPosition(cord, 18);
	probe.y                   = gGame.GetPlayer()->GetPos()->y;
	f32 floorHeight           = FindPlugCordFloor(cord, &probe, -1, 0); // the floor under cord point 18, probed from the player's height
	Vec anchor;
	GetPlayerPlugCordAnchorTransform(&gGame.GetPlayer()->mPlug, &anchor, NULL, NULL);
	if (floorHeight > anchor.y) // above the plug anchor: use the player's own floor
		floorHeight = gGame.GetPlayer()->mFloorHit.mHeight;
	const f32 bounceHeight = 0.2f + floorHeight;
	for (u32 frame = 0; frame < frames; ++frame) {
		const f32 gravity = 0.25f;
		for (s32 i = 0; i < cord->mCount; ++i) {
			if (i < 4)
				points[i].mPos.y += 0.0049f; // the near ends drift up
			else if (i < 10)
				points[i].mPos.y += 0.98f * -gravity * 0.5f; // half gravity on the middle
			else
				points[i].mPos.y += 0.98f * -gravity;
		}
		for (s32 pass = 0; pass < 10; ++pass) { // ten relaxation passes
			PinCordEnds(cord, points);
			for (s32 i = 0; i < cord->mCount - 1; ++i) {
				CVec& a        = points[i].mPos;
				CVec& b        = points[i + 1].mPos;
				CVec delta     = b - a;
				f32 distance   = PSVECDistance(&b, &a);
				bool pinned    = i == 0 && cord->mEndSource[0];                          // the pinned end pulls instead of moving
				f32 restLength = !pinned && i == cord->mCount - 2 ? 5.0f : cord->mSpeed; // the last segment relaxes to 5.0
				CVec step      = delta / distance * (0.7f * (restLength - distance));
				if (pinned) {
					a.Set(*cord->mEndSource[0]);
					cord->mPull = step * -1.0f;
				} else {
					a -= step;
				}
				b += step;
			}
			PinCordEnds(cord, points);
		}
		for (s32 i = 0; i < cord->mCount; ++i) {
			if (points[i].mPos.y < bounceHeight) // bounce, damped
				points[i].mPos.y = bounceHeight - 0.8f * points[i].mSpeed.y;
		}
		// flag 8: objects push the cord aside; the GameCube had the scan inline here
		if (cord->mFlags & 8)
			PushPlugCordPointsFromObjects(cord);
		for (s32 i = 0; i < cord->mCount; ++i)
			points[i].mTarget = points[i].mPos;
	}
	s32 old   = cord->mMode;
	s32 state = gGame.GetPlayer()->mPlug.mConnection;
	if (state < 0)
		cord->mMode = 3;
	else {
		s32 kind = (state >> 8) & 255;
		if (kind == 0)
			cord->mMode = 0;
		else if (kind == 1)
			cord->mMode = 1;
		else if (kind == 2)
			cord->mMode = 2;
		else if (kind == 3)
			cord->mMode = 4;
		else
			cord->mMode = 0;
	}
	if (cord->mMode != old) {
		switch (cord->mMode) {
		case 1:
			ResetSparks(cord->mNodes, 0xff00ff, 1, 8, 1);
			ConfigurePlugWireEffect(&gGame.GetPlayer()->mPlug.mWire, 0, -1, 0.4f, 0xff00ff);
			break;
		case 2:
			ResetSparks(cord->mNodes, 0x6400ffff, 1, 8, 1);
			ConfigurePlugWireEffect(&gGame.GetPlayer()->mPlug.mWire, 0, -1, 1, 0x6400ffff);
			break;
		case 3:
			ResetSparks(cord->mNodes, 0xff0064ff, -1, 8, 1);
			ConfigurePlugWireEffect(&gGame.GetPlayer()->mPlug.mWire, 0, -1, 1, 0xff0064ff);
			break;
		case 4:
			ResetSparks(cord->mNodes, 0xff, -1, 1, 2);
			ConfigurePlugWireEffect(&gGame.GetPlayer()->mPlug.mWire, -1, 0x52, 1, 0xff);
			break;
		case 0:
		default:
			ResetSparks(cord->mNodes, 0, 0, 0, 0);
			ClearWireEffect(&gGame.GetPlayer()->mPlug.mWire);
			break;
		}
	}
	UpdatePlugCordNodes(&cord->mNodes, cord->mPoints, cord->mCount, frames);
}

// draws the cord a segment at a time; the Wii moves the GX setup to the callers and keeps
// this body, with its own SRT-matrix and cylinder helpers
/**
 * @note Address: 0x80112700
 * @note Size: 0x218
 */
// NONMATCHING: retail stores 0.9 * mWidth into the scale after the loop (0x801128E4), as GameCube retail does (0x800DA9A8)
extern "C" void DrawPlugCordSegments(XObjPlugCord* cord, Mtx view, f32 scaleX, f32 scaleY, f32 scaleZ)
{
	MtxP selectedView = view != NULL ? view : gGame.mGs.mCamera->mViewMtx;
	Mtx combined, local;
	Vec scale, rotation, position;
	scale.x = scale.y = cord->mWidth;
	for (s32 i = 0; i < cord->mCount - 2; ++i) {
		CVec* current = &cord->mPoints[i].mPos;
		CVec* next    = &cord->mPoints[i + 1].mPos;
		f32 x         = next->x - current->x;
		f32 y         = next->y - current->y;
		f32 z         = next->z - current->z;
		rotation.x    = atan2(-y, nw4r::math::FSqrt(x * x + z * z));
		rotation.y    = atan2(x, z);
		rotation.z    = 0.0f;
		position.x    = 0.5f * (current->x + next->x);
		position.y    = 0.5f * (current->y + next->y);
		position.z    = 0.5f * (current->z + next->z);
		// NONMATCHING: retail recomputes &mPoints[i + 1] as (i + 1) * 0x30 every iteration
		// and keeps the view pointer in r25; the compiler folds the address into the
		// point pointer chain instead, which shifts every callee-saved register choice.
		scale.z = 0.5f * PSVECDistance(current, next);
		HSD_MtxSRT(local, &scale, &rotation, &position);
		PSMTXConcat(selectedView, local, combined);
		DrawGsCylinderWithMatrix(&gGame.mGs, combined, cord->mColor, 6);
	}
}

// the cord's spark-node draw entry: sets the GS state the GameCube's DrawPlugCordNodes set
// itself, then hands the embedded node block to the split-off draw
/**
 * @note Address: 0x80112918
 * @note Size: 0x114
 */
extern "C" void DrawPlugCordNodes(XObjPlugCord* cord, Mtx view, f32 scaleX, f32 scaleY, f32 scaleZ)
{
	MtxP selectedView = view == NULL ? gGame.mGs.mCamera->mViewMtx : view;
	SetGsChannelEnabled(&gGame.mGs, 0, 0);
	gGame.mGs.mCurRenderState->SetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)15);
	gGame.mGs.mCurRenderState->SetZMode((GXBool)1, (GXCompare)3, (GXBool)0);
	DrawPlugCordSparks(&cord->mNodes, selectedView, scaleX, scaleY, scaleZ);
}

// the Wii object keeps the floor list at _174 and answers position/scale through virtuals;
// its flags word at _150 replaces the GameCube's mStatus.mFlags
/**
 * @note Address: 0x80112A2C
 * @note Size: 0x4C4
 */
extern "C" BOOL PushPlugCordPointFromObject(CVec* pos, XObj* object, f32 radius)
{
	const f32 margin = 1.0f;
	if (!(object->mStatus.mFlags & 0x0200000000000000ULL))
		return FALSE;
	if (object->mStatus.mFlags & 0x0c00000000000000ULL)
		return FALSE;
	if (object->mStatus.mFlags & 0x4000000000000000ULL)
		return FALSE;
	CVec point(pos->x, 0.0f, pos->z);
	BOOL pushed = FALSE;
	for (int i = 0; object->mFloors[i].mId != -1; ++i) {
		if (!(object->mFloors[i].mFlags & 1))
			continue;
		CVec origin(*object->GetPos());
		Vec centerOffset = *object->GetScale() * GetFloorCenterOffset(&object->mFloors, i);
		Vec size         = *object->GetScale() * GetFloorExtent(&object->mFloors, i);
		f32 yaw          = DEG2RAD * object->mFloors[i].mYawDegrees;
		f32 angle        = object->mMoveRotate.y + yaw;
		switch (object->mFloors[i].mId) {
		case 0:
		case 1: {
			Mtx translate, local, rotate, scale, world;
			CVec center(0, 0, 0);
			PSMTXTrans(translate, origin.x, origin.y, origin.z);
			PSMTXTrans(local, centerOffset.x, centerOffset.y, centerOffset.z);
			PSMTXScale(scale, size.x, size.y, size.z);
			PSMTXRotRad(rotate, 'y', angle);
			PSMTXConcat(translate, rotate, world);
			PSMTXConcat(world, local, world);
			PSMTXConcat(world, scale, world);
			PSMTXMultVec(world, &center, &center);
			f32 centerY = center.y;
			center.y    = 0.0f;
			f32 reach   = radius + size.x;
			if (PSVECDistance(&center, &point) < reach) {
				CVec direction = (point - center).Normalize();
				CVec edge      = center + direction * reach;
				if (pos->y <= centerY + size.y + margin && pos->y >= centerY - size.y - margin) {
					pos->x = edge.x;
					pos->z = edge.z;
					pushed = TRUE;
				}
			}
			break;
		}
		}
	}
	return pushed;
}

// the object-push pass the GameCube kept inside UpdatePlugCordSimulation, on the Wii a
// function of its own: walk the object table, skip far ones, push every cord point
/**
 * @note Address: 0x80112EF0
 * @note Size: 0x1C4
 */
extern "C" void PushPlugCordPointsFromObjects(XObjPlugCord* cord)
{
	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
		XObj* object = gGame.mXObjs.mObjects[i];
		if (!(object->mStatus.mFlags & 1) || !(object->mStatus.mFlags & 0x10000) || object->mStatus.mFlags & 0x100000
		    || object == gGame.GetPlayer())
			continue;
		Vec pos         = *gGame.GetPlayer()->GetPos();
		CVec* objectPos = object->GetPos();
		f32 dx = objectPos->x - pos.x, dz = objectPos->z - pos.z;
		if (nw4r::math::FSqrt(dx * dx + dz * dz) > 150.0f) // only nearby objects
			continue;
		for (s32 j = 0; j < cord->mCount; ++j)
			PushPlugCordPointFromObject(&cord->mPoints[j].mPos, object, 0);
	}
}

// the highest floor under the probe point: the map first, then every object's floor
// records through the _1C8 virtual, the GameCube's plugcordcollision.cpp
/**
 * @note Address: 0x801130B4
 * @note Size: 0x2E0
 */
extern "C" f32 FindPlugCordFloor(XObjPlugCord* cord, Vec* pos, f32 radius, f32 height)
{
	if (!fn_800C98E0((XObjMap*)gGame.mXObjs.mPools[3].mObjects, pos, cord->mFloorHit.mTriangle, &cord->mFloorHit)) {
		cord->mFloorHit.mTriangle = -1;
		cord->mFloorHit.mTrigon   = -1;
		cord->mFloorHit.mHeight   = pos->y;
	}
	f32 highest = cord->mFloorHit.mHeight;
	CVec contact, push;
	for (s32 i = 0; i < gGame.mXObjs.mObjectCount; ++i) {
		XObj* object = gGame.mXObjs.mObjects[i];
		if (!(object->mStatus.mFlags & 1) || !(object->mStatus.mFlags & 0x10000) || object->mStatus.mFlags & 0x100000)
			continue;
		CVec* objectPos = object->GetPos();
		f32 dx = objectPos->x - pos->x, dz = objectPos->z - pos->z;
		if (nw4r::math::FSqrt(dx * dx + dz * dz) > 100.0f + (radius + object->mFloorXZExtent[0]))
			continue;
		s32 floor = 0;
		while (floor != -1) {
			CVec from(pos->x, pos->y, pos->z), to(pos->x, pos->y, pos->z);
			if (object->TestFloorCollision(&from, &to, radius, height, &push, &contact, &floor, 0) & 1) {
				f32 floorHeight = object->mFloorHeights[object->mHitFloorIndex];
				if (__fpclassifyf(floorHeight) != FP_NAN && pos->y + 1.0f >= floorHeight && floorHeight >= highest)
					highest = floorHeight;
			}
		}
	}
	if (highest > cord->mFloorHit.mHeight)
		cord->mFloorHit.mHeight = highest;
	return cord->mFloorHit.mHeight;
}
