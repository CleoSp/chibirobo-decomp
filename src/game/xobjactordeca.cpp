#include "game/xobjactor.h"
#include "game/cgame.h"
#include "game/cprimitive.h"
#include "game/gmath.h"
#include "game/infoscrn.h"
#include "game/stagedata.h"
#include "game/xchr.h"
#include "game/xobjs.h"

extern "C" {
extern XObjActorDeca::StateFunc lbl_8022DCAC;
extern XObjActorDeca::StateFunc lbl_8022DCB8;
extern const s32 lbl_8020C2B8[];
extern const s32 lbl_8020C34C[5];
CVec fn_800621E0(XObj* object);
void fn_800660E8(InfoScrn* screen, u8 show, s32 mode);
void fn_80068C8C(f32* value, f32* target, f32 step);
bool fn_8011566C(XObjActor* actor);
}

namespace {
const u64 OBJECT_IN_USE          = 1ULL;
const u64 DRAW_OBJECT            = 0x10000ULL;
const u64 MODEL_READ_PENDING     = 0x0040000000000000ULL;
const u64 USE_OBJECT_FLOORS      = 0x0200000000000000ULL;
const u32 RIDING_DECA            = 0x100U;
const u32 ACTOR_BUSY             = 0x2000U;
const u32 PLAYER_MOUNTED         = 0x40000000U;
const u32 PLAYER_ON_FOOT         = 0x20000007U;
const u32 HIDE_MODEL_JOINTS      = 1U;
const u32 USE_HEAD_CAMERA_TARGET = 4U;

// Byte offsets of joint paths in the retail model data.
const s32 HIDE_JOINT_PATH_1  = 0x48 / sizeof(s32);
const s32 HIDE_JOINT_PATH_2  = 0x54 / sizeof(s32);
const s32 SHOW_JOINT_PATH_1  = 0x64 / sizeof(s32);
const s32 SHOW_JOINT_PATH_2  = 0x70 / sizeof(s32);
const s32 TURNING_JOINT_PATH = 0x80 / sizeof(s32);

inline XObj* FindEventObject(CGame& game, s16 id)
{
	return game._5D080 != NULL ? fn_8007F570(&game._5D080, id) : NULL;
}

bool CanLoadProp(CGame& game)
{
	XObjActorTao* tao = reinterpret_cast<XObjActorTao*>(game.mPools[11].mObjects);
	if ((tao->mStatus.mFlags & OBJECT_IN_USE) && !tao->IsFree())
		return false;

	const XObjPool& toys = game.mPools[7];
	for (s32 i = 0; i < 15; ++i) {
		XObjActorToy* toy = reinterpret_cast<XObjActorToy*>(toys.mObjects + i * toys.mStride);
		if (toy->GetKind() != 0x159)
			continue;
		if (!(toy->mStatus.mFlags & OBJECT_IN_USE))
			break;
		if (!fn_8011566C(toy))
			return false;
	}

	XObjActorPapa* papa = reinterpret_cast<XObjActorPapa*>(game.mPools[10].mObjects);
	return !(papa->mStatus.mFlags & OBJECT_IN_USE) || papa->IsFree();
}

HSD_JObj* FindPropMount(XObjActorDeca* deca)
{
	const s32 path[] = { 0, 5 };
	HSD_JObj* mount  = FindJointByPath(deca->mJObj, path, 2);
	JOBJ_H_ASSERT_TEXT(996, mount, "jobj");
	return mount;
}

void MountProp(XObjActorDeca* deca, HSD_JObj* mount)
{
	Mtx offset, pose;
	PSMTXTrans(offset, 0.0f, -3.0f, -4.0f);
	PSMTXConcat(HSD_JObjGetMtxPtr(mount), offset, pose);
	XObj* prop = deca->_A50;
	HSD_JObjCopyMtx(prop->mJObj, pose);

	if (deca->mStatus.mFlags & DRAW_OBJECT)
		prop->mStatus.mFlags |= DRAW_OBJECT;
	else
		prop->mStatus.mFlags &= ~DRAW_OBJECT;
	prop->mStatus.mFlags &= ~USE_OBJECT_FLOORS;
}
} // namespace

// XObjActorDeca::vf124
/**
 * @note Address: 0x8012F940
 * @note Size: 0x8B8 (US)
 */
extern "C" s32 HandleEventCommand__13XObjActorDecaFlPl(XObjActorDeca* deca, s32 count, s32* command)
{
	CGame& game     = lbl_8025C400;
	XObjChr* player = game.mPlayer;
	fn_801070A4(deca, count, command);

	if (command[0] == 1) {
		switch (command[1]) {
		case 0:
			fn_8010771C(deca, 5.0f * DEG2RAD);
			break;
		case 1:
			SetActorLookTarget(deca, &game.mPlayer->mMoveTranslate, 5.0f * DEG2RAD);
			break;
		case 2:
			if (FindEventObject(game, command[2]) != NULL)
				SetActorLookTarget(deca, &FindEventObject(game, command[2])->mMoveTranslate, DEG2RAD * command[3]);
			break;
		case 3:
			fn_801076DC(deca, DEG2RAD * command[2], DEG2RAD * command[3]);
			break;
		}
		return 0;
	}
	if (count < 1)
		return 0;

	deca->mCmd[0] = command[0];
	deca->mCmd[1] = count >= 2 ? command[1] : 0;
	for (s32 i = 2; i < 10; ++i)
		deca->mCmd[i] = command[i];
	s32 argument = deca->mCmd[1];
	if (argument == 0xD0)
		deca->mScriptTarget = FindEventObject(game, deca->mCmd[2]);

	switch (deca->mCmd[0]) {
	case 2:
		if (argument == 0)
			deca->_C90.mFlags |= HIDE_MODEL_JOINTS;
		else if (argument == 1)
			deca->_C90.mFlags &= ~HIDE_MODEL_JOINTS;
		break;
	case 3:
		fn_8001E904(reinterpret_cast<CSound*>(&game.mSound), 0x50014, 255);
		if (argument == 0 || argument == 1) {
			deca->_C90.mFlags |= 2U;
			deca->mTargetJointYaw = argument == 0 ? PI : 0.0f;
		}
		break;
	case 4:
		deca->_A4C   = argument;
		deca->mState = lbl_8022DCB8;
		fn_8010706C(deca);
		break;
	case 5:
		deca->_A4C = -1;
		if (deca->_A50 != NULL)
			deca->_A50->Release();
		break;
	case 6:
		fn_800660E8(reinterpret_cast<InfoScrn*>(game.mInfoScrn), argument == 1, 1);
		break;
	case 7:
		if (argument == 1) {
			deca->mActorStatus.mFlags |= RIDING_DECA;
			player->_980.mFlags = PLAYER_MOUNTED;
			player->mPadReset   = FALSE;
		} else {
			deca->mActorStatus.mFlags &= ~RIDING_DECA;
			HSD_JObj* dismount = FindJointByPath(deca->mJObj, lbl_8020C34C, 5);
			Vec position       = GetJointPosition(dismount);
			position.y         = 0.0f;
			player->SetPos(position, 0);
			player->_980.mFlags = PLAYER_ON_FOOT;
			player->mPadReset   = TRUE;
			HSD_JObjClearMtxFlags(player->mJObj);
		}
		break;
	case 8:
		if (argument == 1)
			deca->_C90.mFlags |= USE_HEAD_CAMERA_TARGET;
		else
			deca->_C90.mFlags &= ~USE_HEAD_CAMERA_TARGET;
		break;
	case 9:
		if (deca->_A50 != NULL)
			deca->_A50->SetAnim(argument, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
		break;
	default:
		return 0;
	}
	deca->mCmd[0] = 0;
	return 0;
}

// Load a prop and start its animation before handing off to the recurring state.
/**
 * @note Address: 0x801301F8
 * @note Size: 0x6EC (US)
 */
extern "C" void fn_801301F8(XObjActorDeca* deca, u32)
{
	CGame& game = lbl_8025C400;
	switch (deca->_990) {
	case 0:
		if (!CanLoadProp(game))
			return;
		if (deca->_A50 != NULL)
			deca->_A50->Release();
		if (deca->_A4C >= 0) {
			CoordInfo placement(fn_8006EDB4(deca->_A4C));
			deca->_A50 = fn_80132698(reinterpret_cast<UnkXObjList*>(game._9694), &placement, 0, TRUE);
		} else {
			deca->_A50 = NULL;
		}
		deca->mActorStatus.mFlags |= ACTOR_BUSY;
		++deca->_990;
		// fall through
	case 1:
		if (deca->_A50 != NULL) {
			if (deca->_A50->mStatus.mFlags & MODEL_READ_PENDING)
				return;
			game.mStatus.mFlags |= 0x1000ULL;
		}
		++deca->_990;
		// fall through
	case 2:
		if (deca->_A4C >= 0 && deca->_A50 != NULL) {
			deca->_A50->SetScale(1.0f, 1.0f, 1.0f, 0);
			HSD_JObj* mount = FindPropMount(deca);
			deca->_A50->SetAnim(0, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 0.0f, 10.0f);
			MountProp(deca, mount);
		}
		deca->mActorStatus.mFlags &= ~ACTOR_BUSY;
		deca->mState = lbl_8022DCAC;
		fn_8010706C(deca);
		break;
	}
}

// Keep the loaded prop on the model and follow Giga-Robo's visibility.
/**
 * @note Address: 0x801308E4
 * @note Size: 0x434 (US)
 */
extern "C" void fn_801308E4(XObjActorDeca* deca, u32)
{
	if (deca->_A4C >= 0 && deca->_A50 != NULL) {
		deca->_A50->SetScale(1.0f, 1.0f, 1.0f, 0);
		MountProp(deca, FindPropMount(deca));
	}
}

// XObjActorDeca::vf148
/**
 * @note Address: 0x80130D18
 * @note Size: 0xD98 (US)
 */
extern "C" void fn_80130D18(XObjActorDeca* deca, u32 frames)
{
	fn_80107750(deca, frames);
	XObjChr* player = lbl_8025C400.mPlayer;

	if (deca->_C90.mFlags & HIDE_MODEL_JOINTS) {
		HSD_JObj* first = FindJointByPath(deca->mJObj, lbl_8020C2B8 + HIDE_JOINT_PATH_1, 3);
		JOBJ_H_ASSERT_TEXT(996, first, "jobj");
		HSD_JObjSetFlags(first, HIDDEN);
		HSD_JObj* second = FindJointByPath(deca->mJObj, lbl_8020C2B8 + HIDE_JOINT_PATH_2, 4);
		JOBJ_H_ASSERT_TEXT(996, second, "jobj");
		HSD_JObjSetFlags(second, HIDDEN);
	} else {
		HSD_JObj* first = FindJointByPath(deca->mJObj, lbl_8020C2B8 + SHOW_JOINT_PATH_1, 3);
		JOBJ_H_ASSERT_TEXT(996, first, "jobj");
		HSD_JObjClearFlags(first, HIDDEN);
		HSD_JObj* second = FindJointByPath(deca->mJObj, lbl_8020C2B8 + SHOW_JOINT_PATH_2, 4);
		JOBJ_H_ASSERT_TEXT(996, second, "jobj");
		HSD_JObjClearFlags(second, HIDDEN);
	}

	fn_80068C8C(&deca->mJointYaw, &deca->mTargetJointYaw, 0.1f);
	HSD_JObj* turningJoint = FindJointByPath(deca->mJObj, lbl_8020C2B8 + TURNING_JOINT_PATH, 5);
	JOBJ_H_ASSERT_TEXT(996, turningJoint, "jobj");
	if (deca->mJointYaw != turningJoint->rotate.y) {
		if (turningJoint->flags & USE_QUATERNION) {
			Vec euler = { turningJoint->rotate.x, deca->mJointYaw, turningJoint->rotate.z };
			Quaternion rotation;
			EulerToQuat(&euler, &rotation);
			HSD_JObjSetRotation(turningJoint, &rotation);
		} else {
			HSD_JObjSetRotationY(turningJoint, deca->mJointYaw);
		}
	}

	if ((deca->mActorStatus.mFlags & RIDING_DECA) && (player->_980.mFlags & PLAYER_MOUNTED)) {
		const s32 seatPath[] = { 0, 3 };
		HSD_JObj* seat       = FindJointByPath(deca->mJObj, seatPath, 2);
		Mtx mount;
		PSMTXCopy(HSD_JObjGetMtxPtr(seat), mount);
		Vec mountScale;
		HSD_MtxGetScale(mount, &mountScale);
		const CVec playerScale = fn_800621E0(player);
		Mtx scale, rotation, offset, pose;
		PSMTXScale(scale, playerScale.x / mountScale.x, playerScale.y / mountScale.y, playerScale.z / mountScale.z);
		PSMTXConcat(mount, scale, pose);
		PSMTXRotRad(rotation, 'y', 0.0f);
		PSMTXConcat(pose, rotation, pose);
		PSMTXTrans(offset, 4.5f, -2.3f, 0.0f);
		PSMTXConcat(pose, offset, pose);
		HSD_JObjCopyMtx(player->mJObj, pose);
	}
}
