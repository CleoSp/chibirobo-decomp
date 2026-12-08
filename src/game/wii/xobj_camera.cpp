// the scene camera's file: the CCamera virtuals the game defines here and the
// XObjScnCam overrides in 0x800C733C-0x800C7C54
#include "Version.h"

#include "rvl_msl/PowerPC_EABI_Support/MSL_C/MSL_Common/math_api.h" // the Wii MSL's out-of-line __fpclassifyf

#include "nw4r/g3d/g3d_camera.h" // revolution/gx.h has to win over dolphin's here

#include "game/wii/cgame.h"
#include "game/wii/xobj.h"
#include "game/wii/xobjcamera.h"
#include "game/wii/globals.h"
#include "game/wii/ut.h"

#include "nw4r/math/math_arithmetic.h"

#include "revolution/mtx.h"

#include <math.h>

extern MEMAllocator gWiiPadAllocator;
extern f32 gScreenWidthScale;

/**
 * @note Address: 0x800C733C
 * @note Size: 0x1A8
 */
// NONMATCHING: the staged scene check is retail's shape (two flag values, the second read off the first before the ScnRoot construct); the
// residue is register choice (flag regs swapped, two saved regs instead of three), the placement of the FALSE return and the assert's
// string addressing
BOOL XObjScnCam::LoadFromPlacement(const CoordInfo& info)
{
	if (!XObj::LoadFromPlacement(info)) {
		return FALSE;
	}
	BOOL ready = FALSE;
	BOOL scn   = mObject.m_pScnMdl != NULL && mObject.m_resFile.HasResAnmScn();
	if (scn && mObject.m_resFile.GetResAnmScnNumEntries() != 0) {
		ready = TRUE;
	}
	if (ready) {
		m_pScnRoot = nw4r::g3d::ScnRoot::Construct(&gWiiPadAllocator, NULL, 1, 1, 1, 1);
		NW4R_ASSERT_PTR_FILELINE(__FILE__, 0x20, m_pScnRoot);
	}
	return TRUE;
}

/**
 * @note Address: 0x800C74E4
 * @note Size: 0x98
 */
void XObjScnCam::Release()
{
	if (m_pScnRoot != NULL) {
		gGame.mMotionControlCamera.mCamera.vf2C();
		gGame.mMotionControlCamera.mCamera.vf68();
		ClearAnim();
		m_pScnRoot->Destroy();
		m_pScnRoot = NULL;
	}
	XObj::Release();
}

/**
 * @note Address: 0x800C757C
 * @note Size: 0x14
 */
void CCamera::vf2C()
{
	mProjectionSource = NULL;
	mProjectionDirty  = TRUE;
}

/**
 * @note Address: 0x800C7590
 * @note Size: 0x14
 */
void CCamera::vf68()
{
	mViewSource  = NULL;
	mView.mDirty = TRUE;
}

/**
 * @note Address: 0x800C75A4
 * @note Size: 0x4C
 */
void XObjScnCam::UpdateObject(u32 frames)
{
	XObj::UpdateObject(frames);
	if (m_pScnRoot != NULL) {
		m_pScnRoot->CalcWorld();
		m_pScnRoot->CalcView();
		m_pScnRoot->UpdateFrame();
	}
}

/**
 * @note Address: 0x800C75F0
 * @note Size: 0x4
 */
void XObjScnCam::DrawObjectEffects()
{
}

/**
 * @note Address: 0x800C75F4
 * @note Size: 0xFC
 */
// the discarded else-call of GetResAnmScnNumEntries is what retail emits;
// whether the source asked for the count in an assertion or a check is not known
void XObjScnCam::SetAnmScn(u32 id, f32 frame, f32 rate)
{
	if (m_pScnRoot != NULL) {
		if (id < mObject.m_resFile.GetResAnmScnNumEntries()) {
			CObj::SetAnmScn(id, frame, rate);
			BOOL has = mObject.m_resFile.HasResAnmScn();
			m_pScnRoot->SetAnmScn(has ? mObject.m_resources.scn : NULL);
			m_pScnRoot->CalcWorld();
			m_pScnRoot->CalcView();
			Vec zero    = { 0, 0, 0 };
			mAnimOffset = zero;
			mAnimAngle  = 0.0f;
		} else {
			mObject.m_resFile.GetResAnmScnNumEntries();
		}
	}
}

/**
 * @note Address: 0x800C76F0
 * @note Size: 0x74
 */
void XObjScnCam::ReleaseModelWork()
{
	if (m_pScnRoot != NULL) {
		m_pScnRoot->RemoveAnmScn();
		mObject.ReleaseWork();
	}
	gGame.mMotionControlCamera.mCamera.vf2C();
	gGame.mMotionControlCamera.mCamera.vf68();
}

/**
 * @note Address: 0x800C7764
 * @note Size: 0x4B8
 */
// NONMATCHING: copies the scene's current nw4r camera into the game camera each frame:
// projection, the view matrix offset by mAnimOffset/mAnimAngle, eye, posture and viewport. first
// honest pass, the reader's matrix slot is not modelled
extern "C" void fn_800C7764(XObjScnCam* self, CCamera* camera)
{
	BOOL active = FALSE;
	if ((self->mStatus.mFlags & 0x1ULL) == 1 && self->m_pScnRoot != NULL && self->m_pScnRoot->GetAnmScn() != NULL) {
		active = TRUE;
	}
	if (!active) {
		return;
	}
	nw4r::g3d::Camera cam       = self->m_pScnRoot->GetCurrentCamera();
	nw4r::g3d::CameraData& data = cam.ref();
	if (data.flags & nw4r::g3d::CameraData::FLAG_PROJ_ORTHO) {
		camera->mType             = 2;
		camera->mTop              = data.projTop;
		camera->mBottom           = data.projBottom;
		camera->mLeft             = data.projLeft * gScreenWidthScale;
		camera->mRight            = data.projRight * gScreenWidthScale;
		camera->mNear             = data.projNear;
		camera->mFar              = data.projFar;
		camera->mProjectionDirty  = TRUE;
		camera->mIsOrtho          = 1.0f;
		camera->mProjectionSource = NULL;
		camera->mScale            = gScreenWidthScale;
	} else if (data.flags & nw4r::g3d::CameraData::FLAG_PROJ_FRUSTUM) {
		camera->mType             = 1;
		camera->mTop              = data.projTop;
		camera->mBottom           = data.projBottom;
		camera->mLeft             = data.projLeft * gScreenWidthScale;
		camera->mRight            = data.projRight * gScreenWidthScale;
		camera->mNear             = data.projNear;
		camera->mFar              = data.projFar;
		camera->mProjectionDirty  = TRUE;
		camera->mIsOrtho          = 0.0f;
		camera->mProjectionSource = NULL;
		camera->mScale            = gScreenWidthScale;
	} else {
		camera->mType             = 0;
		camera->mFov              = data.projFovy;
		camera->mAspect           = data.projAspect * gScreenWidthScale;
		camera->mNear             = data.projNear;
		camera->mFar              = data.projFar;
		camera->mProjectionDirty  = TRUE;
		camera->mIsOrtho          = 0.0f;
		camera->mProjectionSource = NULL;
		camera->mScale            = gScreenWidthScale;
	}
	static nw4r::math::MTX34 viewMtx;
	cam.GetCameraMtx(&viewMtx);
	Mtx trans;
	Mtx rot;
	Mtx out;
	PSMTXTrans(trans, -self->mAnimOffset.x, -self->mAnimOffset.y, -self->mAnimOffset.z);
	PSMTXRotRad(rot, 'y', -self->mAnimAngle);
	PSMTXConcat(rot, trans, out);
	PSMTXConcat(viewMtx, out, viewMtx);
	camera->vf64(viewMtx);
	Vec pos;
	cam.GetPosition((nw4r::math::VEC3*)&pos);
	pos.x += self->mAnimOffset.x;
	pos.y += self->mAnimOffset.y;
	pos.z += self->mAnimOffset.z;
	camera->SetEye(pos);
	nw4r::g3d::Camera::PostureInfo info;
	cam.GetPosture(&info);
	Vec target;
	Vec angle;
	switch (info.tp) {
	case nw4r::g3d::Camera::POSTURE_LOOKAT: {
		target.x = info.cameraTarget.x + self->mAnimOffset.x;
		target.y = info.cameraTarget.y + self->mAnimOffset.y;
		target.z = info.cameraTarget.z + self->mAnimOffset.z;
		camera->SetInterest(target);
		camera->SetUp(*(const Vec*)&info.cameraUp);
		camera->CalcAngle();
		break;
	}
	case nw4r::g3d::Camera::POSTURE_ROTATE: {
		angle.x = info.cameraRotate.x * DEG2RAD;
		angle.y = info.cameraRotate.y * DEG2RAD + self->mAnimAngle;
		angle.z = info.cameraRotate.z * DEG2RAD;
		camera->SetAngle(angle);
		break;
	}
	case nw4r::g3d::Camera::POSTURE_AIM: {
		target.x = info.cameraTarget.x + self->mAnimOffset.x;
		target.y = info.cameraTarget.y + self->mAnimOffset.y;
		target.z = info.cameraTarget.z + self->mAnimOffset.z;
		camera->SetInterest(target);
		Vec up   = { 0.0f, info.cameraTwist, 0.0f };
		CVec sum = camera->mView.mAngle + up;
		angle.x  = sum.x;
		angle.y  = sum.y;
		angle.z  = sum.z;
		camera->SetAngle(angle);
		camera->CalcUp();
		break;
	}
	}
	f32 x;
	f32 y;
	f32 w;
	f32 h;
	f32 near;
	f32 far;
	cam.GetViewport(&x, &y, &w, &h, &near, &far);
	camera->vf88(x, y, w, h, near, far);
}

/**
 * @note Address: 0x800C7C1C
 * @note Size: 0x24
 */
void CCamera::SetUp(const Vec& up)
{
	mView.mUp.Set(up.x, up.y, up.z);
	mView.mDirty = TRUE;
}

/**
 * @note Address: 0x800C7C40
 * @note Size: 0xC
 */
void XObjScnCam::InitializeObject()
{
	m_pScnRoot = NULL;
}
