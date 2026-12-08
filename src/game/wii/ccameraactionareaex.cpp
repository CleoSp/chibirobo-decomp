#include "game/wii/ccameraaction.h"
#include "game/wii/caminfo.h"
#include <math.h>
#include "game/wii/stagedata.h"
#include "game/wii/cgame.h"
#include "game/wii/xobjchr.h"
#include "Version.h"
#include "game/gmath.h"
extern "C" {
#include <dolphin/os.h>
}

extern "C" void BuildCameraAreaGroups(CCameraActionAreaEx* state);
extern "C" void UpdateCameraAreaIndexFromPlayer(CCameraActionAreaEx* state, s32 unused);
extern "C" void LoadCameraAreaTables(CCameraActionAreaEx* state);

static inline BOOL ContainsPoint(const CamAreaInfo& area, Vec& pos)
{
	Vec a = area.GetCorner(0);
	Vec b = area.GetCorner(1);
	Vec c = area.GetCorner(2);
	Vec d = area.GetCorner(3);
	return IsPointInsideQuadXZ(&pos, &a, &b, &c, &d) && pos.y <= area.GetTop() && pos.y >= area.GetBottom();
}

static s32 CountAreaRecords(const CamAreaRecord* records)
{
	s32 count = 0;
	if (records != NULL) {
		while (records[count]._00 != -1)
			++count;
	}
	return count;
}

/**
 * @note Address: 0x801541A8
 * @note Size: 0x50
 */
extern "C" f32 GetAreaCameraFovForHeightLevel(CCameraActionAreaEx* state, s32 level)
{
	f32 scale;
	switch (level) { // the zoom level scales the base fov
	case 0:
	default:
		scale = 0.8f;
		break;
	case 1:
		scale = 1.0f;
		break;
	case 2:
		scale = 1.5f;
		break;
	case 3:
		scale = 2.0f;
		break;
	}
	return scale * state->mBaseFov;
}

/**
 * @note Address: 0x80153B54
 * @note Size: 0x654
 */
// NONMATCHING: retail tests for the table end at the top of both loops, copies each group eye through a
// temporary CVec before the store, and has a copy of the default case of its own for three entries
extern "C" void BuildCameraAreaGroups(CCameraActionAreaEx* state)
{
	if (state->mCameraInfo == NULL)
		return;

	CamAreaEntry* entry = state->mEntryPool[0];
	for (s32 i = 0; state->mCameraInfo[i].mGroupId != -1; ++i, ++entry) {
		CamInfo camera(&state->mCameraInfo[i]);
		entry->mInterest = camera.GetInterest();
		entry->mEye      = camera.GetEye();
		entry->mAngle
		    = CVec(0.0f, atan2(entry->mInterest.x - entry->mEye.x, entry->mInterest.z - entry->mEye.z), 0.0f); // eye to interest yaw
		entry->mFov = camera.GetFov();
		entry->mId  = i;
	}

	s32 first         = 0;
	CamInfoData* data = state->mCameraInfo;
	s32 group         = 0;
	while (data->mGroupId != -1) {
		CamAreaSlot& slot = state->mGroups[group];
		slot.mEntries     = state->mEntryPool[first];
		slot.mGroupId     = group;

		s32 count = 0;
		while (data->mGroupId == group) {
			++count;
			++data;
		}
		slot.mEntryCount = count;
		first += count;
		++group;
	}
	state->mGroupCount = group;

	for (s32 i = 0; i < state->mGroupCount; ++i) {
		CamAreaSlot& slot           = state->mGroups[i];
		const CamAreaEntry* entries = slot.mEntries;
		switch (slot.mEntryCount) {
		case 0:
			break;
		case 1:
			slot.mEye = entries[0].mEye;
			break;
		case 2:
			slot.mEye = entries[0].mEye + (entries[1].mEye - entries[0].mEye) / 2.0f;
			break;
		case 4: // use the midpoint of the quad's diagonal
			slot.mEye = entries[0].mEye + (entries[2].mEye - entries[0].mEye) / 2.0f;
			break;
		default: { // use the centroid of the first three entries
			CVec midpoint = entries[0].mEye + (entries[1].mEye - entries[0].mEye) / 2.0f;
			slot.mEye     = midpoint + (entries[2].mEye - midpoint) / 3.0f;
			break;
		}
		}
	}
}

/**
 * @note Address: 0x801538F0
 * @note Size: 0xC8
 */
// NONMATCHING: retail clears each table pointer and count (and the camera info pointer) before it calls the getter
extern "C" void LoadCameraAreaTables(CCameraActionAreaEx* state)
{
	state->mAreaExRecords = GetStageCameraAreaExRecords();
	state->mAreaExCount   = CountAreaRecords(state->mAreaExRecords);
	state->mAreaRecords   = GetStageCameraAreaRecords();
	state->mAreaCount     = CountAreaRecords(state->mAreaRecords);
	state->mCameraInfo    = GetStageCameraInfoRecords();
	BuildCameraAreaGroups(state);
}

// the Wii build splits it in two: this C++ step (0x80153A84) falls back on the map camera outside every area,
// the C step below reads the area's action
// NONMATCHING: MWCC -ipa file inlines GetCameraAreaMode(state, index) without the CamAreaInfo wrapper; retail
// keeps the tail call
s32 GetCameraAreaMode(CCameraActionAreaEx* state)
{
	s32 index = state->mActiveArea;
	if (index == -1)
		return CAMACTION_MAP;
	return GetCameraAreaMode(state, index);
}

extern "C" s32 GetCameraAreaMode(CCameraActionAreaEx* state, s32 index)
{
	s32 mode;
	const CamAreaRecord& area = GetStageCameraAreaRecords()[index];
	switch (area.mCameraAction) {
	case CAMACTION_AREA:
		mode = CAMACTION_AREA;
		break;
	case CAMACTION_MAP:
		mode = CAMACTION_MAP;
		break;
	case -1:
	default:
		// an unset action falls back on the area's bottom; both retails test it both ways
		// (GGTE01 0x80135DE8/0x80135DF8, R24J01 0x80153A3C/0x80153A64)
		if (area.GetBottom() < -5.0f)
			mode = CAMACTION_MAP;
		else if (area.GetBottom() >= -5.0f)
			mode = CAMACTION_AREA;
		break;
	}
	return mode;
}

/**
 * @note Address: N/A
 * @note Size: ?
 */
extern "C" void UpdateCameraAreaIndexFromPlayer(CCameraActionAreaEx* state, s32)
{
	state->mPrevArea    = state->mCurrentArea;
	state->mCurrentArea = FindEnabledCameraAreaContainingPoint(state, *gGame.GetPlayer()->GetPos());
	if (state->mPrevArea != state->mCurrentArea && state->mCurrentArea != -1)
		state->mActiveArea = state->mCurrentArea;
}

/**
 * @note Address: 0x80153184
 * @note Size: 0x76C
 */
void CCameraActionAreaEx::DrawDebug3d()
{
	if (mAreaRecords == NULL)
		return;
	// [0..4] cycle per area, [5] marks the camera path between a group's entries
	u32 colors[7] = { 0xFF000064, 0x00FF0064, 0x0000FF64, 0xFFFF0064, 0xFF00FF64, 0xFFFFFF64, 0xFF960064 };
	f32 scale     = 2.0f / nw4r::math::FSqrt(3.0f);
	for (s32 i = 0; i < mAreaCount; ++i) {
		u16 flags = CamAreaInfo(&mAreaRecords[i]).mRecord->mFlags & 4;
		if (flags == 0) // skip areas whose camera is off
			continue;
		static s32 selected = 0;
		selected            = i;
		CPad pad(3);
		if (pad.mPad->mTrigger & (1ULL << (GameCubeDPad + 1))) { // d-pad right
			if (++selected >= mAreaCount)
				selected = mAreaCount - 1;
		} else if (pad.mPad->mTrigger & (1ULL << GameCubeDPad)) { // d-pad left
			if (--selected <= 0)
				selected = 0;
		}

		CamAreaInfo area(&mAreaRecords[selected]);
		CVec a     = area.GetCorner(0);
		CVec b     = area.GetCorner(1);
		CVec c     = area.GetCorner(2);
		f32 top    = area.GetTop();
		f32 bottom = area.GetBottom();
		f32 width  = PSVECDistance(&a, &b);
		f32 depth  = PSVECDistance(&b, &c);
		f32 height = fabs(top - bottom);
		Vec center = a + (c - a) / 2.0f;
		width /= scale;
		height /= scale;
		depth /= scale;
		center.y = (top - bottom) / 2.0f + bottom;
		DrawGsCube(&gGame.mGs, colors[selected % 5], center.x, center.y, center.z, 0.0f, 0.0f, 0.0f, width, height, depth);

		s32 index           = selected;
		CamAreaEntry* entry = mGroups[index].mEntries;
		for (s32 j = 0; j < mGroups[index].mEntryCount; ++j, ++entry) {
			CVec pos, next;
			pos  = entry->mEye;
			next = j == mGroups[index].mEntryCount - 1 ? mGroups[index].mEntries[0].mEye : entry[1].mEye; // wraps
			DrawGsLineSegment(&gGame.mGs, NULL, pos.x, pos.y, pos.z, colors[5], next.x, next.y, next.z, colors[5]);
			DrawGsSphere(&gGame.mGs, colors[index % 5], 12, 16, pos.x, pos.y, pos.z, 0.0f, 0.0f, 0.0f, 3.0f, 3.0f, 3.0f);
			CVec angle  = entry->mAngle;
			f32 sine    = sin(angle.y);
			f32 cosine  = cos(angle.y);
			f32 offsetX = 15.0f * sine;
			f32 offsetZ = 15.0f * cosine;
			DrawGsLineSegment(&gGame.mGs, NULL, entry->mEye.x, entry->mEye.y, entry->mEye.z, 0xFFFF, entry->mEye.x + offsetX, entry->mEye.y,
			                  entry->mEye.z + offsetZ, 0xFFFF);
		}
		DrawGsSphere(&gGame.mGs, colors[index % 5], 12, 16, mGroups[index].mEye.x, mGroups[index].mEye.y, mGroups[index].mEye.z, 0.0f, 0.0f,
		             0.0f, 3.0f, 3.0f, 3.0f);
	}
}

/**
 * @note Address: 0x80152B30
 * @note Size: 0x654
 */
// NONMATCHING: GameCube retail loads the base of the header-made corner Vecs at entry and rotates the yaw,
// top - bottom and the height among f29-f31.
// Wii: the area selection, geometry and cube draw match; aggregate temporary lifetimes, stack slots and registers remain
extern "C" void DrawMapCameraAreaDebug3D(CCameraActionAreaEx* state, s32 mode)
{
	// callers only pass 0 or 1
	CamAreaRecord* records;
	s32 count;
	if (mode == 0) {
		records = state->mAreaRecords;
		count   = state->mAreaCount;
	}
	if (mode == 1) {
		records = state->mAreaExRecords;
		count   = state->mAreaExCount;
	}
	if (records == NULL)
		return;
	u32 colors[7] = { 0xFF000064, 0x00FF0064, 0x0000FF64, 0xFFFF0064, 0xFF00FF64, 0xFFFFFF64, 0xFF960064 };
	f32 scale     = 2.0f / nw4r::math::FSqrt(3.0f);
	for (s32 i = 0; i < count; ++records, ++i) {
		static s32 selected = 0;
		selected            = i;
		CamAreaInfo area(records);
		if (area.IsDisabled())
			continue;
		CVec a     = area.GetCorner(0);
		CVec b     = area.GetCorner(1);
		CVec c     = area.GetCorner(2);
		f32 top    = area.GetTop();
		f32 bottom = area.GetBottom();
		f32 ax     = a.x;
		f32 az     = a.z;
		f32 bx     = b.x;
		f32 bz     = b.z;
		// Both retails make and discard the first PSVECSubtract + PSVECMag and the second PSVECMag
		// (GGTE01 0x80136ED8..0x80136F10, R24J01 0x80152F08..0x80152F40), which the GameCube source
		// omits; the second PSVECSubtract computes edge for PSVECNormalize below.
		Vec edge, from, to;
		from.x = bx;
		from.y = top;
		from.z = bz;
		to.x   = c.x;
		to.y   = top;
		to.z   = c.z;
		PSVECSubtract(&from, &to, &edge);
		PSVECMag(&edge);
		from.x = ax;
		from.y = top;
		from.z = az;
		to.x   = bx;
		to.y   = top;
		to.z   = bz;
		PSVECSubtract(&to, &from, &edge);
		PSVECMag(&edge);
		f32 yaw;
		if (az - 0.01f < bz && bz < az + 0.01f) { // an axis-aligned quad needs no yaw
			yaw = 0.0f;
		} else {
			from.x = 1.0f;
			from.y = 0.0f;
			from.z = 0.0f;
			PSVECNormalize(&edge, &edge);
			yaw = acos(PSVECDotProduct(&from, &edge));
		}
		f32 width  = PSVECDistance(&a, &b);
		f32 depth  = PSVECDistance(&b, &c);
		f32 height = fabs(top - bottom);
		Vec center = a + (c - a) / 2.0f;
		width /= scale;
		height /= scale;
		depth /= scale;
		center.y = (top - bottom) / 2.0f + bottom;
		DrawGsCube(&gGame.mGs, colors[selected % 5], center.x, center.y, center.z, 0.0f, yaw, 0.0f, width, height, depth);
	}
}

/**
 * @note Address: 0x80152880
 * @note Size: 0x2B0
 */
extern "C" s32 CollectCameraAreasContainingPoint(CCameraActionAreaEx* state, Vec pos, s32* ids)
{
	s32 count = 0;
	for (s32 i = 0; i < state->mAreaExCount; ++i) {
		if (ContainsPoint(CamAreaInfo(&state->mAreaExRecords[i]), pos)) {
			*ids++ = i;
			++count;
		}
	}
	return count;
}

/**
 * @note Address: 0x801525D8
 * @note Size: 0x2A8
 */
s32 FindFirstCameraAreaContainingPoint(CCameraActionAreaEx* state, Vec pos)
{
	s32 index = -1;
	for (s32 i = 0; i < state->mAreaExCount; ++i) {
		if (ContainsPoint(CamAreaInfo(&state->mAreaExRecords[i]), pos)) {
			index = i;
			break;
		}
	}
	return index;
}

/**
 * @note Address: 0x80152324
 * @note Size: 0x2B4
 */
// NONMATCHING: corner evaluation order, stack/register allocation, and retail's index-and-break loop differ
extern "C" s32 FindEnabledCameraAreaContainingPoint(CCameraActionAreaEx* state, Vec pos)
{
	for (s32 i = 1; i < state->mAreaCount; ++i) { // record 0 is reserved
		CamAreaInfo area(&state->mAreaRecords[i]);
		if (!area.IsCameraOff() && ContainsPoint(area, pos))
			return i;
	}
	return -1;
}

/**
 * @note Address: 0x80152268
 * @note Size: 0xBC
 */
// NONMATCHING: MWCC -ipa file inlines GetCameraAreaMode(state, index); retail keeps the call
extern "C" void SetCameraAreaIndexAndBaseFov(CCameraActionAreaEx* state, s32 index)
{
	if (state->mAreaRecords != NULL && state->mCameraInfo != NULL) {
		state->mActiveArea  = index;
		state->mCurrentArea = index;
		state->mPrevArea    = index;
		f32 fov;
		s32 mode = GetCameraAreaMode(state);
		if (mode == CAMACTION_AREA) {
			fov = CamInfo(&state->mCameraInfo[state->mGroups[state->mActiveArea].mEntries->mId]).GetFov();
		} else {
			fov = 30.5f; // other modes use a fixed fov
		}
		state->mBaseFov = fov;
	}
}

/**
 * @note Address: 0x80152130
 * @note Size: 0x138
 */
// NONMATCHING: MWCC -ipa file inlines FindEnabledCameraAreaContainingPoint and GetCameraAreaMode(state, index);
// retail keeps both calls
extern "C" void UpdateCameraAreaIndexAndBaseFov(CCameraActionAreaEx* state, s32 unused)
{
	if (state->mAreaRecords != NULL && state->mCameraInfo != NULL) {
		UpdateCameraAreaIndexFromPlayer(state, unused);
		if (state->mPrevArea != state->mCurrentArea && state->mCurrentArea != -1) {
			f32 fov;
			s32 mode = GetCameraAreaMode(state);
			if (mode == CAMACTION_AREA) {
				fov = CamInfo(&state->mCameraInfo[state->mGroups[state->mActiveArea].mEntries->mId]).GetFov();
			} else {
				fov = 30.5f; // other modes use a fixed fov
			}
			state->mBaseFov = fov;
		}
	}
}

/**
 * @note Address: 0x801520EC
 * @note Size: 0x44
 */
// NONMATCHING (Wii only): MWCC inlines LoadCameraAreaTables into this wrapper, even with the definition
// moved behind it; Wii retail keeps the call.
extern "C" void LoadStageCameraAreaState(CCameraActionAreaEx* state)
{
	LoadCameraAreaTables(state);
	state->mCurrentArea = -1;
	state->mPrevArea    = -1;
	state->mActiveArea  = -1;
	state->mBaseFov     = 30.5f;
}

/**
 * @note Address: 0x80151FCC
 * @note Size: 0x120
 */
extern "C" void InitCameraAreaEntries(CCameraActionAreaEx* state)
{
	// the compiler emits its array dtor, CamAreaEntry's ctor and dtor at 0x80153AE0 to 0x80153B14
	static CamAreaEntry gCameraAreaEntries[2048];
	for (int i = 0; i < 2048; ++i)
		state->mEntryPool[i] = &gCameraAreaEntries[i];
	state->mPrevZoomLevel = 1;
	state->mZoomLevel     = 1;
}

/**
 * @note Address: 0x801541F8
 * @note Size: 0x68
 */
CCameraActionAreaEx::~CCameraActionAreaEx()
{
}

// 0x80154260
CamAreaSlot::~CamAreaSlot()
{
}

// the Wii binary places this __sinit (0x801542A0) after the destructors
CCameraActionAreaEx gCameraAreaState;

/**
 * @note Address: 0x80154310
 * @note Size: 0x10
 */
CamAreaSlot::CamAreaSlot()
{
}
