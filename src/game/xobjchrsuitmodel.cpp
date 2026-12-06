#include "game/cgame.h"
#include "game/hsd_cobj.h"
#include "game/ut.h"
#include "game/xchr.h"
#include "game/xobjchr.h"

extern "C" void fn_800A2E88(XObj* player, BOOL hidden);

// Both versions of the head are child lists rooted at the same model joint.
static inline void ReplaceHead(XObjChr& player, HSD_JObj* head)
{
	s32 headPath[]  = { 0, 1, 0 };
	HSD_JObj* mount = FindJointByPath(player.mJObj, headPath, ARRAY_SIZE(headPath));
	mount->child    = head;
	for (HSD_JObj* joint = mount->child; joint != NULL; joint = joint->next)
		joint->parent = mount;
}

static inline HSD_JObj* FindAttachmentIdleJoint(HSD_JObj* root)
{
	s32 path[] = { 0, 1, 0, 1, 2, 0, 0, 5 };
	return FindJointByPath(root, path, ARRAY_SIZE(path));
}

static inline HSD_JObj* FindHeadToolMount(HSD_JObj* root)
{
	s32 path[] = { 0, 1, 0, 1, 2, 0, 0, 4 };
	return FindJointByPath(root, path, ARRAY_SIZE(path));
}

static inline HSD_JObj* FindPopperMount(HSD_JObj* root)
{
	s32 path[] = { 0, 1, 0, 1, 3 };
	return FindJointByPath(root, path, ARRAY_SIZE(path));
}

/**
 * @note Address: 0x800B7D54
 * @note Size: 0xAFC
 */
extern "C" void fn_800B7D54(XObjChr* player)
{
	if (!(player->mStatus.mFlags & 1ULL) || player->mSuitJoint[player->mSuit] == NULL)
		return;

	player->ClearAnim();
	player->ApplyTransform();
	if (player->GetAttachment() == 2)
		fn_800A2E88(player, FALSE);

	ReplaceHead(*player, player->mSuitJoint[player->mSuit]);
	s32 idlePaths[][9] = {
		{ 0, 1, 0, 1, 2, 0, 0, 1, 0 },
		{ 0, 1, 0, 1, 2, 0, 0, 1, 1 },
		{ 0, 1, 0, 1, 2, 0, 0, 3, 0 },
		{ 0, 1, 0, 1, 2, 0, 0, 3, 1 },
	};
	for (s32 i = 0; i < ARRAY_SIZE(idlePaths); ++i)
		player->mIdleJoint[i].mJObj = FindJointByPath(player->mJObj, idlePaths[i], ARRAY_SIZE(idlePaths[i]));

	player->mAttachmentIdleJoint = FindAttachmentIdleJoint(player->mJObj);
	player->mCopterObj.SetParent(FindHeadToolMount(player->mJObj));
	player->mPopperObj.SetParent(FindPopperMount(player->mJObj));
	player->mRadarObj.SetParent(FindHeadToolMount(player->mJObj));
	player->mOXObj.SetParent(FindHeadToolMount(player->mJObj));
	s32 aimPath[] = { 0, 1, 0, 1, 2 };
	for (s32 i = 0; i < ARRAY_SIZE(player->mJointRot); ++i) {
		CJointRot& rotation = player->mJointRot[i];
		if (rotation.mObj != NULL)
			rotation.mJoint = FindJointByPath(rotation.mObj->mJObj, aimPath, ARRAY_SIZE(aimPath));
	}

	if (!(lbl_8025C400.mStatus.mFlags & 0x100ULL))
		fn_800A30EC(player, 0);
	if (player->GetAttachment() == 2)
		fn_800A2E88(player, TRUE);
	player->SetAnim(0x11, FALSE, NULL, NULL, NULL, 0.0f, 1.0f, 1.0f, 10.0f);
	player->_A2C = 3;
}

/**
 * @note Address: 0x800B8850
 * @note Size: 0x674
 */
extern "C" void fn_800B8850(XObjChr* player)
{
	s32 animId     = player->mAnimId;
	HSD_AObj* anim = GetAObj(player->mJObj);
	f32 frame      = anim != NULL ? HSD_AObjGetCurrentFrame(anim) : 0.0f;
	player->ClearAnim();
	player->ApplyTransform();
	ReplaceHead(*player, player->mSuitJoint[0]);
	player->SetAnim(animId, TRUE, NULL, NULL, NULL, frame, 1.0f, 1.0f, 10.0f);
	player->mAttachmentIdleJoint = FindAttachmentIdleJoint(player->mJObj);
	player->mCopterObj.SetParent(FindHeadToolMount(player->mJObj));
	player->mPopperObj.SetParent(FindPopperMount(player->mJObj));
	player->mRadarObj.SetParent(FindHeadToolMount(player->mJObj));
	player->mOXObj.SetParent(FindHeadToolMount(player->mJObj));

	XObj& costume = player->mSuitObj[player->mSuit];
	if (costume.mStatus.mFlags & 1ULL)
		costume.Release();
	if (player->mSuitJoint[player->mSuit] != NULL)
		player->mSuitJoint[player->mSuit] = NULL;
	player->mSuitAnim.Release();
}
