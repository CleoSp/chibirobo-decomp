#include "Version.h"
#include "game/cjobj.h"
#include "game/cjobjset.h"

extern "C" f32 PSVECDistance(Vec* a, Vec* b);

// unused, but they sit at the start of this file's rodata
static const f32 lbl_9_rodata_0[2][9] = {
	{ 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
	{ 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
};

// CGame
extern "C" u8 lbl_8025C400[];

#define MAINGAME_AT(type, offset) (*(type*)(lbl_8025C400 + (offset)))

#if defined(VERSION_JP)
#define STAGE07_SOUND       (&MAINGAME_AT(u8, 0xE713C))
#define STAGE07_FIELD_E5DDC (&MAINGAME_AT(Vec, 0xE50F4))
#else
#define STAGE07_SOUND       (&MAINGAME_AT(u8, 0xE7E24))
#define STAGE07_FIELD_E5DDC (&MAINGAME_AT(Vec, 0xE5DDC))
#endif

extern "C" s32 fn_8001E6C8(void* obj, s32 id);
extern "C" s32 fn_8001DF00(void* obj, Vec* pos, s32 arg);
extern "C" void fn_8001E468(void* obj, s32 id, s32 arg, s32 arg2);

// in rel/trash.cpp and rel/fafa.cpp
extern "C" void DrawTrashStack(void* arg);
extern "C" void UpdateTrash(void* arg);
extern "C" void InitTrash(void* arg);
extern "C" s32 CmdIsNearTrashbox(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdCancelTrash(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdEndTrash(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdGetTrashResult(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdStartTrash(s32 cmd, s32 arg, s32* arg2);
extern "C" void SetFafaPartVisibility(s32 mode);

// one child step then path[i] sibling steps per level
static inline HSD_JObj* GetJObjByPath(HSD_JObj* jobj, s32* path, s32 depth)
{
	s32 i;
	s32 j;

	if (jobj == NULL) {
		return NULL;
	}
	for (i = 0; i < depth; i++, path++) {
		jobj = jobj == NULL ? NULL : jobj->child;
		for (j = 0; j < *path; j++) {
			jobj = jobj == NULL ? NULL : jobj->next;
			if (jobj == NULL) {
				return NULL;
			}
		}
	}
	return jobj;
}

struct Stage07Actor {
#if defined(VERSION_JP)
	u8 _00[0xC0]; // _00
#else
	u8 _00[0xC8]; // _00
#endif
	Vec _C8;       // _C8 (JP: _C0)
	u8 _D4[0x154]; // _D4 (JP: _CC)
	u64 _228;      // _228 (JP: _220)
	u8 _230[0x8];  // _230 (JP: _228)
	s32* _238;     // _238 (JP: _230)
};

struct Stage07Game {
#if defined(VERSION_JP)
	u8 _00[0x9804]; // _00
#else
	u8 _00[0x984C]; // _00
#endif
	u8* mPool;                    // _984C (JP: _9804)
	u8 _9850[0xC];                // _9850 (JP: _9808)
	s32 mPoolEntrySize;           // _985C (JP: _9814)
	Stage07Actor* mActors[0x400]; // _9860 (JP: _9818)
	s32 mActorCount;              // _A860 (JP: _A818)
};

#define STAGE07_GAME ((Stage07Game*)lbl_8025C400)

struct Stage07PoolEntry {
	HSD_JObj* jobj; // _00
#if defined(VERSION_JP)
	u8 _04[0x238]; // _04
#else
	u8 _04[0x240]; // _04
#endif
	s32* _244; // _244 (JP: _23C)
};

extern "C" s32 CmdAddObjFlagList(s32 cmd, s32 count, s32* values);
extern "C" void SetObj37PartVisibility(s32 mode);
extern "C" s32 CmdSetObj37PartVisibility(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdSetFafaPartVisibility(s32 cmd, s32 arg, s32* arg2);
extern "C" s32 CmdNop(s32 cmd, s32 arg, s32* arg2);
extern "C" void DrawStage(void* arg);
extern "C" void UpdateStage(void* arg);
extern "C" void InitStage(void* arg);

typedef void (*RelSlotFunc)(void* arg);
typedef s32 (*RelCmdFunc)(s32 cmd, s32 arg, s32* arg2);

extern "C" {
RelSlotFunc _prolog_slots[7] = { InitStage, UpdateStage, DrawStage };
RelCmdFunc _prolog_cmds[]    = {
    CmdNop,
    CmdSetFafaPartVisibility,
    CmdSetObj37PartVisibility,
    CmdStartTrash,
    CmdGetTrashResult,
    CmdEndTrash,
    (RelCmdFunc)CmdAddObjFlagList,
    CmdCancelTrash,
    CmdIsNearTrashbox,
};
}

/**
 * @note Address: stage07 .text 0x78
 * @note Size: 0xF10
 */
extern "C" void SetObj37PartVisibility(s32 mode)
{
	CJObj jobj;
	s32 size = STAGE07_GAME->mPoolEntrySize;
	u8* pool = STAGE07_GAME->mPool;
	s32 i;

	for (i = 0; i < 0x120; i++) {
		Stage07PoolEntry* entry = (Stage07PoolEntry*)(pool + i * size);
		s32* type               = entry->_244;
		if ((type != NULL ? *type : -1) != 0x37) {
			continue;
		}
		switch (mode) {
		case 0: {
			s32 path0[2] = { 0, 1 };
			jobj.Attach(GetJObjByPath(entry->jobj, path0, 2));
			HSD_JObjSetFlags(jobj.mJObj, HIDDEN);
			s32 path1[2] = { 0, 2 };
			jobj.Attach(GetJObjByPath(entry->jobj, path1, 2));
			HSD_JObjSetFlags(jobj.mJObj, HIDDEN);
			break;
		}
		case 1: {
			s32 path0[2] = { 0, 1 };
			jobj.Attach(GetJObjByPath(entry->jobj, path0, 2));
			HSD_JObjClearFlags(jobj.mJObj, HIDDEN);
			s32 path1[2] = { 0, 2 };
			jobj.Attach(GetJObjByPath(entry->jobj, path1, 2));
			HSD_JObjSetFlags(jobj.mJObj, HIDDEN);
			break;
		}
		case 2: {
			s32 path0[2] = { 0, 1 };
			jobj.Attach(GetJObjByPath(entry->jobj, path0, 2));
			HSD_JObjSetFlags(jobj.mJObj, HIDDEN);
			s32 path1[2] = { 0, 2 };
			jobj.Attach(GetJObjByPath(entry->jobj, path1, 2));
			HSD_JObjClearFlags(jobj.mJObj, HIDDEN);
			break;
		}
		case 3: {
			s32 path0[2] = { 0, 1 };
			jobj.Attach(GetJObjByPath(entry->jobj, path0, 2));
			HSD_JObjClearFlags(jobj.mJObj, HIDDEN);
			s32 path1[2] = { 0, 2 };
			jobj.Attach(GetJObjByPath(entry->jobj, path1, 2));
			HSD_JObjClearFlags(jobj.mJObj, HIDDEN);
			break;
		}
		}
		break;
	}
}

/**
 * @note Address: stage07 .text 0xF88
 * @note Size: 0x88
 */
// CJObj::~CJObj, inline

/**
 * @note Address: stage07 .text 0x1010
 * @note Size: 0x48
 */
// CVec::~CVec, inline

/**
 * @note Address: stage07 .text 0x1058
 * @note Size: 0x28
 */
extern "C" s32 CmdSetObj37PartVisibility(s32 cmd, s32 arg, s32* arg2)
{
	SetObj37PartVisibility(arg2[0]);
	return 0;
}

/**
 * @note Address: stage07 .text 0x1080
 * @note Size: 0x28
 */
extern "C" s32 CmdSetFafaPartVisibility(s32 cmd, s32 arg, s32* arg2)
{
	SetFafaPartVisibility(arg2[0]);
	return 0;
}

/**
 * @note Address: stage07 .text 0x10A8
 * @note Size: 0x8
 */
extern "C" s32 CmdNop(s32 cmd, s32 arg, s32* arg2)
{
	return 0;
}

/**
 * @note Address: stage07 .text 0x10B0
 * @note Size: 0x20
 */
extern "C" void DrawStage(void* arg)
{
	DrawTrashStack(arg);
}

/**
 * @note Address: stage07 .text 0x10D0
 * @note Size: 0x110
 */
extern "C" void UpdateStage(void* arg)
{
	Stage07Actor* actor;
	void* obj = STAGE07_SOUND;
	s32 i;

	if (fn_8001E6C8(obj, 0x1000D)) {
		for (i = 0; i < STAGE07_GAME->mActorCount; i++) {
			actor = STAGE07_GAME->mActors[i];
			if ((actor->_228 & 1) && (actor->_228 & 0x10000) && *actor->_238 == 0xD0) {
				PSVECDistance(STAGE07_FIELD_E5DDC, &actor->_C8);
				fn_8001E468(obj, 0x1000D, fn_8001DF00(obj, &actor->_C8, 1), 0);
			}
		}
	}
	UpdateTrash(arg);
}
// UpdateStage

/**
 * @note Address: stage07 .text 0x11E0
 * @note Size: 0x20
 */
extern "C" void InitStage(void* arg)
{
	InitTrash(arg);
}

/**
 * @note Address: stage07 .text 0x1200
 * @note Size: 0xD4
 */
// CJObj::SetTranslateX, inline

/**
 * @note Address: stage07 .text 0x12D4
 * @note Size: 0xD4
 */
// CJObj::SetTranslateY, inline

/**
 * @note Address: stage07 .text 0x13A8
 * @note Size: 0xD4
 */
// CJObj::SetTranslateZ, inline

/**
 * @note Address: stage07 .text 0x147C
 * @note Size: 0xD4
 */
// CJObj::SetScaleX, inline

/**
 * @note Address: stage07 .text 0x1550
 * @note Size: 0xD4
 */
// CJObj::SetScaleY, inline

/**
 * @note Address: stage07 .text 0x1624
 * @note Size: 0xD4
 */
// CJObj::SetScaleZ, inline

/**
 * @note Address: stage07 .text 0x16F8
 * @note Size: 0x1A8
 */
// CJObj::SetRotationX, inline
// SetRotationX

/**
 * @note Address: stage07 .text 0x18A0
 * @note Size: 0x1A8
 */
// CJObj::SetRotationY, inline
// SetRotationY

/**
 * @note Address: stage07 .text 0x1A48
 * @note Size: 0x1A8
 */
// CJObj::SetRotationZ, inline
// SetRotationZ

/**
 * @note Address: stage07 .text 0x1BF0
 * @note Size: 0x178
 */
// CJObj::SetTranslate, the three float one, inline
// SetTranslate

/**
 * @note Address: stage07 .text 0x1D68
 * @note Size: 0x158
 */
// CJObj::SetTranslate, the vector one, inline
// SetTranslate

/**
 * @note Address: stage07 .text 0x1EC0
 * @note Size: 0x178
 */
// CJObj::SetScale, the three float one, inline
// SetScale

/**
 * @note Address: stage07 .text 0x2038
 * @note Size: 0x158
 */
// CJObj::SetScale, the vector one, inline
// SetScale

/**
 * @note Address: stage07 .text 0x2190
 * @note Size: 0x22C
 */
// CJObj::SetRotation, the three float one, inline
// SetRotation

/**
 * @note Address: stage07 .text 0x23BC
 * @note Size: 0x20C
 */
// CJObj::SetRotation, the vector one, inline

/**
 * @note Address: stage07 .text 0x25C8
 * @note Size: 0x80
 */
// CJObj::SetAnimRate, inline
