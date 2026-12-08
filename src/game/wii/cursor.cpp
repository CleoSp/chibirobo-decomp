// The object classes' small virtuals (0x8004330C on): Cursor's, CObj's and XObj's. The three
// this-adjusting thunks at 0x800444F0-0x80044507 come out with Cursor's vtable.
#include "game/wii/coordinfo.h"
#include "game/wii/cursor.h"

// the three steppers: each vec, its target and its speed lie as one CObjVec, which xobj.h still
// spells as three members

// the scale a matrix carries. retail expands it in both GetJointScale: each keeps the vec
// HSD_MtxGetScale fills in and, behind it in the frame, an unnamed copy it reads the result from.
// the name is ours
static inline Vec GetMtxScale(MtxP mtx)
{
	Vec scale;
	HSD_MtxGetScale(mtx, &scale);
	return scale;
}

/**
 * @note Address: 0x8004330C
 * @note Size: 0x4
 */
void Cursor::InitializeObject()
{
	XObj::InitializeObject();
}

/**
 * @note Address: 0x80043310
 * @note Size: 0x38
 */
void Cursor::ResetObjectState()
{
	XObj::ResetObjectState();
	mAngleSpeed = 0.0f;
	mAngle      = 0.0f;
}

/**
 * @note Address: 0x80043348
 * @note Size: 0x2C
 */
BOOL Cursor::LoadFromPlacement(const CoordInfo& info)
{
	if (XObj::LoadFromPlacement(info)) {
		return TRUE;
	}
	return FALSE;
}

/**
 * @note Address: 0x80043374
 * @note Size: 0x88
 */
// Cursor's update, spins it
void Cursor::UpdateObject(u32 frames)
{
	mAngle = fmod(mAngleSpeed * (f32)frames + mAngle, TWO_PI);
	SetRotationZ(mAngle);
	XObj::UpdateObject(frames);
}

/**
 * @note Address: 0x800433FC
 * @note Size: 0xC
 */
void CObj::SetRotationZ(f32 z)
{
	mMoveRotate.z  = z;
	mMoveTarget1.z = z;
}

/**
 * @note Address: 0x80043408
 * @note Size: 0x14
 */
void Cursor::DrawObject()
{
	DrawWithView(NULL);
}

/**
 * @note Address: 0x8004341C
 * @note Size: 0x4
 */
void CObj::ExecCallback_CALC_WORLD(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* obj, u32 param, void* info)
{
}

/**
 * @note Address: 0x80043420
 * @note Size: 0x4
 */
void CObj::ExecCallbackC(nw4r::math::MTX34* pMtxArray, nw4r::g3d::ResMdl mdl, nw4r::g3d::FuncObjCalcWorld* pFuncObj)
{
}

/**
 * @note Address: 0x80043424
 * @note Size: 0x8
 */
void CObj::ReleaseModelWork()
{
	mObject.ReleaseWork();
}

/**
 * @note Address: 0x8004342C
 * @note Size: 0x8C
 */
bool CObj::IsAnimEnd(f32 frames)
{
	f32 frame = GetAnimFrame();
	f32 end   = GetAnimEndFrame();
	return frame + mAnimRate[0] * frames >= end;
}

/**
 * @note Address: 0x800434B8
 * @note Size: 0x14
 */
f32 CObj::GetAnimRate()
{
	return GetAnimRate(0);
}

/**
 * @note Address: 0x800434CC
 * @note Size: 0x10
 */
f32 CObj::GetAnimRate(s32 index)
{
	return mAnimRate[index];
}

/**
 * @note Address: 0x800434DC
 * @note Size: 0x3C
 */
f32 CObj::GetNodeRotateZ(nw4r::g3d::ResNode node)
{
	return mObject.GetNodeRotate(node).z;
}

/**
 * @note Address: 0x80043518
 * @note Size: 0xB8
 */
// NONMATCHING: retail builds the vec in a temporary of its own (z first) and copy-constructs the
// result from it; this build constructs the result in place, 0x1C bytes shorter. The source form
// that keeps the temporary is not found (a named local, a const local and an inline operator ruled out);
// the GameCube unit matches with this source, so the Wii unit's build applies NRVO where retail does not
CVec NW_Obj::GetNodeRotate(const nw4r::g3d::ResNode node) const
{
	const nw4r::g3d::ResNodeData& data = node.ref();
	CVec rotate(DEG2RAD * data.rot.x, DEG2RAD * data.rot.y, DEG2RAD * data.rot.z);
	return rotate;
}

/**
 * @note Address: 0x800435D0
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateZ(const char* name)
{
	return GetNodeRotateZ(GetResNode(name));
}

/**
 * @note Address: 0x80043624
 * @note Size: 0x8
 */
nw4r::g3d::ResNode CObj::GetResNode(const char* name)
{
	return mObject.m_resMdl.GetResNode(name);
}

/**
 * @note Address: 0x8004362C
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateZ(u32 index)
{
	return GetNodeRotateZ(GetResNode(index));
}

/**
 * @note Address: 0x80043680
 * @note Size: 0x8
 */
nw4r::g3d::ResNode CObj::GetResNode(u32 index)
{
	return mObject.m_resMdl.GetResNode(index);
}

/**
 * @note Address: 0x80043688
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateZ()
{
	return GetNodeRotateZ(GetResNode());
}

/**
 * @note Address: 0x800436DC
 * @note Size: 0xC
 */
nw4r::g3d::ResNode CObj::GetResNode()
{
	return mObject.m_resMdl.GetResNode((u32)0);
}

/**
 * @note Address: 0x800436E8
 * @note Size: 0x3C
 */
f32 CObj::GetNodeRotateY(nw4r::g3d::ResNode node)
{
	return mObject.GetNodeRotate(node).y;
}

/**
 * @note Address: 0x80043724
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateY(const char* name)
{
	return GetNodeRotateY(GetResNode(name));
}

/**
 * @note Address: 0x80043778
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateY(u32 index)
{
	return GetNodeRotateY(GetResNode(index));
}

/**
 * @note Address: 0x800437CC
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateY()
{
	return GetNodeRotateY(GetResNode());
}

/**
 * @note Address: 0x80043820
 * @note Size: 0x3C
 */
f32 CObj::GetNodeRotateX(nw4r::g3d::ResNode node)
{
	return mObject.GetNodeRotate(node).x;
}

/**
 * @note Address: 0x8004385C
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateX(const char* name)
{
	return GetNodeRotateX(GetResNode(name));
}

/**
 * @note Address: 0x800438B0
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateX(u32 index)
{
	return GetNodeRotateX(GetResNode(index));
}

/**
 * @note Address: 0x80043904
 * @note Size: 0x54
 */
f32 CObj::GetNodeRotateX()
{
	return GetNodeRotateX(GetResNode());
}

/**
 * @note Address: 0x80043958
 * @note Size: 0x30
 */
CVec CObj::GetNodeTranslate(nw4r::g3d::ResNode node)
{
	return mObject.GetNodeTranslate(node);
}

/**
 * @note Address: 0x80043988
 * @note Size: 0x8C
 */
CVec NW_Obj::GetNodeTranslate(const nw4r::g3d::ResNode node) const
{
	const nw4r::g3d::ResNodeData& data = node.ref();
	CVec result;
	result.Set(data.translate.x, data.translate.y, data.translate.z);
	return result;
}

/**
 * @note Address: 0x80043A14
 * @note Size: 0x6C
 */
CVec CObj::GetNodeTranslate(const char* name)
{
	return GetNodeTranslate(GetResNode(name));
}

/**
 * @note Address: 0x80043A80
 * @note Size: 0x6C
 */
CVec CObj::GetNodeTranslate(u32 index)
{
	return GetNodeTranslate(GetResNode(index));
}

/**
 * @note Address: 0x80043AEC
 * @note Size: 0x68
 */
CVec CObj::GetNodeTranslate()
{
	return GetNodeTranslate(GetResNode());
}

/**
 * @note Address: 0x80043B54
 * @note Size: 0xF4
 */
// NONMATCHING: retail reads mObject.m_pScnMdl and tests it ahead of saving the registers, and loads the three
// floats of the temporary CVec in the opposite registers (z in f0); the frame and the rest are retail's
// the translation column of the node's world matrix
CVec CObj::GetWorldPos(nw4r::g3d::ResNode node)
{
	MtxP mtx = GetNodeWorldMtx(node);
	Vec pos  = CVec(mtx[0][3], mtx[1][3], mtx[2][3]);
	return CVec(pos.x, pos.y, pos.z);
}

/**
 * @note Address: 0x80043C48
 * @note Size: 0x6C
 */
CVec CObj::GetWorldPos(const char* name)
{
	return GetWorldPos(GetResNode(name));
}

/**
 * @note Address: 0x80043CB4
 * @note Size: 0x6C
 */
CVec CObj::GetWorldPos(u32 index)
{
	return GetWorldPos(GetResNode(index));
}

/**
 * @note Address: 0x80043D20
 * @note Size: 0x68
 */
CVec CObj::GetWorldPos()
{
	return GetWorldPos(GetResNode());
}

/**
 * @note Address: 0x80043D88
 * @note Size: 0x68
 */
// NONMATCHING: one instruction out of place, retail reads mObject.m_pScnMdl ahead of saving r31 (an early
// return, a conditional expression and an inline test were tried)
MtxP CObj::GetWorldMtx(const char* name)
{
	if (mObject.m_pScnMdl != NULL) {
		return GetWorldMtx(GetResNode(name));
	}
	return NULL;
}

/**
 * @note Address: 0x80043DF0
 * @note Size: 0x68
 */
// NONMATCHING: one instruction out of place, retail reads mObject.m_pScnMdl ahead of saving r31 (an early
// return, a conditional expression and an inline test were tried)
MtxP CObj::GetWorldMtx(u32 index)
{
	if (mObject.m_pScnMdl != NULL) {
		return GetWorldMtx(GetResNode(index));
	}
	return NULL;
}

/**
 * @note Address: 0x80043E58
 * @note Size: 0x68
 */
// NONMATCHING: one instruction out of place, retail reads mObject.m_pScnMdl ahead of saving r31 (an early
// return, a conditional expression and an inline test were tried)
MtxP CObj::GetWorldMtx()
{
	if (mObject.m_pScnMdl != NULL) {
		return GetWorldMtx(GetResNode());
	}
	return NULL;
}

/**
 * @note Address: 0x80043EC0
 * @note Size: 0x1C
 */
void CObj::SetScale(const Vec& scale)
{
	SetScale(scale.x, scale.y, scale.z);
}

/**
 * @note Address: 0x80043EDC
 * @note Size: 0x1C
 */
void CObj::SetRot(f32 x, f32 y, f32 z)
{
	mMoveRotate.x  = x;
	mMoveRotate.y  = y;
	mMoveRotate.z  = z;
	mMoveTarget1.x = x;
	mMoveTarget1.y = y;
	mMoveTarget1.z = z;
}

/**
 * @note Address: 0x80043EF8
 * @note Size: 0x1C
 */
void CObj::SetRot(const Vec& rot)
{
	SetRot(rot.x, rot.y, rot.z);
}

/**
 * @note Address: 0x80043F14
 * @note Size: 0x1C
 */
void CObj::SetPos(const Vec& pos)
{
	SetPos(pos.x, pos.y, pos.z);
}

/**
 * @note Address: 0x80043F30
 * @note Size: 0xC
 */
void CObj::SetScaleZ(f32 z)
{
	mMoveScale.z   = z;
	mMoveTarget2.z = z;
}

/**
 * @note Address: 0x80043F3C
 * @note Size: 0xC
 */
void CObj::SetScaleY(f32 y)
{
	mMoveScale.y   = y;
	mMoveTarget2.y = y;
}

/**
 * @note Address: 0x80043F48
 * @note Size: 0xC
 */
void CObj::SetScaleX(f32 x)
{
	mMoveScale.x   = x;
	mMoveTarget2.x = x;
}

/**
 * @note Address: 0x80043F54
 * @note Size: 0xC
 */
void CObj::SetRotationY(f32 y)
{
	mMoveRotate.y  = y;
	mMoveTarget1.y = y;
}

/**
 * @note Address: 0x80043F60
 * @note Size: 0xC
 */
void CObj::SetRotationX(f32 x)
{
	mMoveRotate.x  = x;
	mMoveTarget1.x = x;
}

/**
 * @note Address: 0x80043F6C
 * @note Size: 0xC
 */
void CObj::SetTranslateZ(f32 z)
{
	mMoveTranslate.z = z;
	mMoveTarget0.z   = z;
}

/**
 * @note Address: 0x80043F78
 * @note Size: 0xC
 */
void CObj::SetTranslateY(f32 y)
{
	mMoveTranslate.y = y;
	mMoveTarget0.y   = y;
}

/**
 * @note Address: 0x80043F84
 * @note Size: 0xC
 */
void CObj::SetTranslateX(f32 x)
{
	mMoveTranslate.x = x;
	mMoveTarget0.x   = x;
}

/**
 * @note Address: 0x80043F90
 * @note Size: 0x10
 */
nw4r::g3d::ResNode CObj::GetRootResNode()
{
	return GetResNode();
}

/**
 * @note Address: 0x80043FA0
 * @note Size: 0x8
 */
BOOL CObj::StepScale(f32 frames)
{
	return ((CObjVec*)&mMoveScale)->Step(frames);
}

/**
 * @note Address: 0x80043FA8
 * @note Size: 0x8
 */
BOOL CObj::StepRotate(f32 frames)
{
	return ((CObjVec*)&mMoveRotate)->Step(frames);
}

/**
 * @note Address: 0x80043FB0
 * @note Size: 0x8
 */
BOOL CObj::StepTranslate(f32 frames)
{
	return ((CObjVec*)&mMoveTranslate)->Step(frames);
}

/**
 * @note Address: 0x80043FB8
 * @note Size: 0x8
 */
nw4r::g3d::ResNode XObj::GetResNode(u32 index)
{
	return mObject.m_resMdl.GetResNode(index);
}

/**
 * @note Address: 0x80043FC0
 * @note Size: 0xC
 */
nw4r::g3d::ResNode XObj::GetResNode()
{
	return mObject.m_resMdl.GetResNode((u32)0);
}

/**
 * @note Address: 0x80043FCC
 * @note Size: 0x30
 */
f32 XObj::GetScaleZ()
{
	return GetScale()->z;
}

/**
 * @note Address: 0x80043FFC
 * @note Size: 0x8
 */
CVec* XObj::GetScale()
{
	return &mMoveScale;
}

/**
 * @note Address: 0x80044004
 * @note Size: 0x30
 */
f32 XObj::GetScaleY()
{
	return GetScale()->y;
}

/**
 * @note Address: 0x80044034
 * @note Size: 0x30
 */
f32 XObj::GetScaleX()
{
	return GetScale()->x;
}

/**
 * @note Address: 0x80044064
 * @note Size: 0x8
 */
f32 XObj::GetRotZ()
{
	return mMoveRotate.z;
}

/**
 * @note Address: 0x8004406C
 * @note Size: 0x8
 */
f32 XObj::GetRotY()
{
	return mMoveRotate.y;
}

/**
 * @note Address: 0x80044074
 * @note Size: 0x8
 */
f32 XObj::GetRotX()
{
	return mMoveRotate.x;
}

/**
 * @note Address: 0x8004407C
 * @note Size: 0x30
 */
f32 XObj::GetPosZ()
{
	return GetPos()->z;
}

/**
 * @note Address: 0x800440AC
 * @note Size: 0x30
 */
f32 XObj::GetPosY()
{
	return GetPos()->y;
}

/**
 * @note Address: 0x800440DC
 * @note Size: 0x30
 */
f32 XObj::GetPosX()
{
	return GetPos()->x;
}

/**
 * @note Address: 0x8004410C
 * @note Size: 0x7C
 */
void XObj::GetJointScale(nw4r::g3d::ResNode node, Vec* out)
{
	Vec scale = GetMtxScale(GetWorldMtx(node));
	out->x    = scale.x;
	out->y    = scale.y;
	out->z    = scale.z;
}

/**
 * @note Address: 0x80044188
 * @note Size: 0x8C
 */
CVec XObj::GetJointScale(nw4r::g3d::ResNode node)
{
	Vec scale = GetMtxScale(GetWorldMtx(node));
	return CVec(scale.x, scale.y, scale.z);
}

/**
 * @note Address: 0x80044214
 * @note Size: 0x10
 */
CVec XObj::GetJointTranslate(const char* name)
{
	return GetNodeTranslate(name);
}

/**
 * @note Address: 0x80044224
 * @note Size: 0x10
 */
CVec XObj::GetJointTranslate(u32 index)
{
	return GetNodeTranslate(index);
}

/**
 * @note Address: 0x80044234
 * @note Size: 0x10
 */
CVec XObj::GetJointWorldPos(const char* name)
{
	return GetWorldPos(name);
}

/**
 * @note Address: 0x80044244
 * @note Size: 0x10
 */
CVec XObj::GetJointWorldPos(u32 index)
{
	return GetWorldPos(index);
}

/**
 * @note Address: 0x80044254
 * @note Size: 0x10
 */
CVec XObj::GetJointPos(const char* name)
{
	return GetWorldPos(name);
}

/**
 * @note Address: 0x80044264
 * @note Size: 0x10
 */
CVec XObj::GetJointPos(u32 index)
{
	return GetWorldPos(index);
}

/**
 * @note Address: 0x80044274
 * @note Size: 0x38
 */
CVec XObj::GetJointPos(nw4r::g3d::ResNode node)
{
	return GetWorldPos(node);
}

/**
 * @note Address: 0x800442AC
 * @note Size: 0x14
 */
BOOL XObj::HasModel()
{
	return mObject.m_pScnMdl != NULL;
}

/**
 * @note Address: 0x800442C0
 * @note Size: 0x78
 */
nw4r::g3d::ResNode XObj::GetResNodeOrFirst(u32 index)
{
	if (index < mObject.m_resMdl.GetResNodeNumEntries()) {
		return GetResNode(index);
	}
	return GetResNode((u32)0);
}

/**
 * @note Address: 0x80044338
 * @note Size: 0x10
 */
nw4r::g3d::ResNode XObj::FindResNode(const char* name)
{
	return GetResNode(name);
}

/**
 * @note Address: 0x80044348
 * @note Size: 0x10
 */
nw4r::g3d::ResNode XObj::vf284(s32 count, s32* args)
{
	return vf280(count, args);
}

/**
 * @note Address: 0x80044358
 * @note Size: 0x6C
 */
void XObj::RequestMoveDir(const Vec* dir, f32 speed)
{
	OnMoveRequest();
	SetMoveDir(dir, speed);
}

/**
 * @note Address: 0x800443C4
 * @note Size: 0x4
 */
void XObj::OnMoveRequest()
{
}

/**
 * @note Address: 0x800443C8
 * @note Size: 0x6C
 */
void XObj::RequestRotateY(f32 target, f32 speed)
{
	OnMoveRequest();
	SetRotateY(target, speed);
}

/**
 * @note Address: 0x80044434
 * @note Size: 0x5C
 */
void XObj::RequestRotationY(f32 y)
{
	OnMoveRequest();
	SetRotationY(y);
}

/**
 * @note Address: 0x80044490
 * @note Size: 0x4
 */
void XObj::OnPushDisplacement(const Vec& displacement)
{
}

/**
 * @note Address: 0x80044494
 * @note Size: 0x8
 */
const void* XObj::GetEventScript()
{
	return mEventScript;
}

/**
 * @note Address: 0x8004449C
 * @note Size: 0x8
 */
s32 XObj::HandleEventCommand(s32, s32*)
{
	return 0;
}

/**
 * @note Address: 0x800444A4
 * @note Size: 0x8
 */
s32 XObj::OnPlayerContact(const CVec&, s32 value)
{
	return value;
}

/**
 * @note Address: 0x800444AC
 * @note Size: 0xC
 */
void XObj::ClearBaseMtx()
{
	mBaseMtxPtr = NULL;
}

/**
 * @note Address: 0x800444B8
 * @note Size: 0x14
 */
void XObj::SetBaseMtx(Mtx mtx)
{
	mBaseMtxPtr = mBaseMtx;
	PSMTXCopy(mtx, mBaseMtx);
}

/**
 * @note Address: 0x800444CC
 * @note Size: 0x1C
 */
Vec XObj::GetCameraTarget()
{
	return mMoveTranslate;
}

/**
 * @note Address: 0x800444E8
 * @note Size: 0x4
 */
void XObj::DrawDebugStatus()
{
}

/**
 * @note Address: 0x800444EC
 * @note Size: 0x4
 */
void XObj::ResetForNewGame()
{
}
