#include "nw4r/g3d/g3d_camera.h"
#include "nw4r/g3d/g3d_fog.h"
#include "nw4r/g3d/g3d_init.h"
#include "nw4r/g3d/g3d_state.h"
#include "game/wii/cgs.h"
#include "game/wii/cgame.h"
#include "game/wii/mm.h"

extern MEMAllocator gWiiPadAllocator;

extern "C" void fn_802AEBF0(WiiGsScene* scene, u32 renderStates, u32 tevStages, u32 channels, u32 texGens)
{
	nw4r::g3d::ScnRoot* m_pRoot = nw4r::g3d::ScnRoot::Construct(&gWiiPadAllocator, NULL, renderStates, tevStages, channels, texGens);
	scene->mHead                = m_pRoot;
	NW4R_ASSERT_PTR_FILELINE(__FILE__, 0x1A, m_pRoot);
	scene->_04 = NULL;
	for (int i = 0; i < 9; i++) {
		scene->mSlots[i]._18       = FALSE;
		scene->mSlots[i].mPosSet   = FALSE;
		scene->mSlots[i].mColorSet = FALSE;
	}
}

extern "C" void fn_802AEDA0(WiiGsScene* scene, u32)
{
	nw4r::g3d::G3dReset();
	scene->mHead->UpdateFrame();
	scene->mHead->CalcVtx();
	scene->mHead->CalcWorld();
	scene->mHead->CalcMaterial();
}

extern "C" void fn_802AEDEC(WiiGsScene* scene, Mtx)
{
	scene->mHead->CalcView();
	scene->mHead->GatherDrawScnObj();
	scene->mHead->ZSort();
	nw4r::g3d::G3DState::Invalidate(0x7FF);
	scene->mHead->DrawOpa();
	scene->mHead->DrawXlu();
}

extern "C" void fn_802AEE44(WiiGsScene* scene, XObj* obj)
{
	if (obj != NULL) {
		scene->_04 = obj->mObject.m_resFile.HasResAnmScn() ? obj->mObject.m_resources.scn : NULL;
	} else {
		scene->_04 = NULL;
	}
	if (scene->_04 == NULL || scene->_04->GetNumFog() == 0) {
		nw4r::g3d::Fog fog = scene->mHead->GetFog(0);
		fog.SetFogType((GXFogType)0);
	}
	if (scene->_04 != NULL) {
		scene->mHead->SetAnmScn(scene->_04);
	} else {
		scene->mHead->RemoveAnmScn();
	}
}

// NONMATCHING: the calls and projection cases match. Retail uses a 0x100 frame; the remaining PostureInfo temporary
// layout and ordering differ, and the named viewport bounds raise this frame to 0x110 while matching the f30/f31 lifetime.
extern "C" void fn_802AEF34(WiiGsScene* scene, CCamera* camera, BOOL flag)
{
	nw4r::g3d::Camera nwCamera = scene->mHead->GetCamera(flag);
	scene->mHead->SetCurrentCamera(flag);
	if (camera->GetProjectionSource() != NULL) {
		nw4r::math::MTX44 projection;
		nw4r::math::MTX44Copy(&projection, (const nw4r::math::MTX44*)camera->GetProjectionSource());
		nwCamera.SetProjectionMtxDirectly(&projection);
	} else {
		switch (camera->mType) {
		case 0:
			nwCamera.SetPerspective(camera->mFov, camera->mAspect, camera->mNear, camera->mFar);
			break;
		case 1:
			nwCamera.SetFrustum(camera->mTop, camera->mBottom, camera->mLeft, camera->mRight, camera->mNear, camera->mFar);
			break;
		case 2:
			nwCamera.SetOrtho(camera->mTop, camera->mBottom, camera->mLeft, camera->mRight, camera->mNear, camera->mFar);
			break;
		}
	}
	if (camera->GetViewSource() != NULL) {
		nw4r::math::MTX34 view;
		PSMTXCopy(camera->GetViewSource(), view);
		nwCamera.SetCameraMtxDirectly(view);
	} else {
		nwCamera.SetPosition(camera->mView.mEye);
		nw4r::g3d::Camera::PostureInfo posture = {
			nw4r::g3d::Camera::POSTURE_LOOKAT,
			camera->mView.mUp,
			camera->mView.mInterest,
		};
		nwCamera.SetPosture(posture);
	}
	f32 viewportNear = camera->mViewport[4];
	f32 viewportFar  = camera->mViewport[5];
	nwCamera.SetViewport(camera->mViewport[0], camera->mViewport[1], camera->mViewport[2], camera->mViewport[3]);
	nwCamera.SetViewportZRange(viewportNear, viewportFar);
	nwCamera.GXSetViewport();
	nwCamera.GXSetProjection();
	nwCamera.GXSetScissor();
	nwCamera.GXSetScissorBoxOffset();
}

extern "C" nw4r::g3d::LightSet fn_802AF8B0(WiiGsScene* scene, int index);

// NONMATCHING: retail keeps VEC3 copies of each light position and direction on the stack, as a by-value vector
// inline (name unknown) would leave them; the x, y, z calls here make none, so frame and registers differ.
extern "C" CLight* fn_802AF1D0(WiiGsScene* scene, CLight* light, MtxP view, BOOL flag)
{
	if (scene->_04 != NULL && flag) {
		nw4r::g3d::LightSet set = fn_802AF8B0(scene, 0);
		if (set.IsValid()) {
			nw4r::g3d::AmbLightObj* ambient = set.GetAmbLightObj();
			CLight* current                 = &scene->mLights[0];
			GXColor color;
			if (ambient != NULL) {
				color.r = ambient->r;
				color.g = ambient->g;
				color.b = ambient->b;
				color.a = ambient->a;
				current->InitAmbient(color.r, color.g, color.b, color.a);
			} else {
				current->InitAmbient(0, 0, 0, 0xFF);
			}
			current->vf2C();
			current++;

			u32 numLights = 0;
			for (u32 i = 0; i < 8; i++) {
				nw4r::g3d::LightObj* lightObj = set.GetLightObj(i);
				if (lightObj != NULL && lightObj->IsEnable() && !lightObj->IsSpecularLight()) {
					lightObj->GetLightColor(&color);
					WiiGsSlot* slot = &scene->mSlots[i + 1];
					if (slot->mColorSet) {
						color = slot->mColor;
						lightObj->InitLightColor(color);
					}
					current->SetColor(color.r, color.g, color.b, color.a);

					nw4r::math::VEC3 pos;
					lightObj->GetLightPos(&pos);
					if (slot->mPosSet) {
						pos = slot->mPos;
						lightObj->InitLightPos(pos.x, pos.y, pos.z);
					}
					GXInitLightPos(current, pos.x, pos.y, pos.z);

					nw4r::math::VEC3 dir;
					lightObj->GetLightDir(&dir);
					if (slot->_18) {
						dir = slot->mDir;
						lightObj->InitLightDir(dir.x, dir.y, dir.z);
					}
					GXInitLightDir(current, dir.x, dir.y, dir.z);

					f32 a0, a1, a2;
					f32 k0, k1, k2;
					lightObj->GetLightAttnA(&a0, &a1, &a2);
					lightObj->GetLightAttnK(&k0, &k1, &k2);
					GXInitLightAttn(current, a0, a1, a2, k0, k1, k2);
					current->vf2C();

					nw4r::g3d::LightObj viewLight = *lightObj;
					Vec viewPos                   = current->GetViewPosition(view);
					Vec viewDir                   = current->GetViewDirection(view);
					viewLight.InitLightPos(viewPos.x, viewPos.y, viewPos.z);
					viewLight.InitLightDir(viewDir.x, viewDir.y, viewDir.z);
					GXLoadLightObjImm(viewLight, (GXLightID)(1 << numLights));
					numLights++;
					current++;
				}
			}
			for (u32 i = 0; i < numLights; i++) {
				scene->mLights[i].mNext = &scene->mLights[i + 1];
			}
			scene->mLights[numLights].mNext = NULL;
		}
		return &scene->mLights[0];
	}

	nw4r::g3d::LightSet set = fn_802AF8B0(scene, 0);
	u32 numLights           = 0;
	u32 lightIndex          = 0;
	for (CLight* current = light; current != NULL; current = current->mNext) {
		u32 flags = current->mFlags;
		if (!(flags & 0x8000)) {
			continue;
		}
		GXColor color = current->GetColor();
		if ((u8)flags == 1) {
			set.SelectAmbLightObj(0);
			nw4r::g3d::AmbLightObj* ambient = set.GetAmbLightObj();
			ambient->r                      = color.r;
			ambient->g                      = color.g;
			ambient->b                      = color.b;
			ambient->a                      = color.a;
			continue;
		}

		set.SelectLightObj(numLights, lightIndex);
		nw4r::g3d::LightObj* lightObj = set.GetLightObj(numLights);
		lightObj->InitLightColor(color);
		CVec pos = current->GetPosition();
		lightObj->InitLightPos(pos.x, pos.y, pos.z);
		CVec dir = current->mInterest;
		PSVECNormalize(&dir, &dir);
		lightObj->InitLightDir(dir.x, dir.y, dir.z);
		f32 a0, a1, a2;
		f32 k0, k1, k2;
		GXGetLightAttnA(current, &a0, &a1, &a2);
		lightObj->InitLightAttnA(a0, a1, a2);
		GXGetLightAttnK(current, &k0, &k1, &k2);
		lightObj->InitLightAttnK(k0, k1, k2);
		lightObj->Enable();

		nw4r::g3d::LightObj viewLight = *lightObj;
		Vec viewPos                   = current->GetViewPosition(view);
		Vec viewDir                   = current->GetViewDirection(view);
		viewLight.InitLightPos(viewPos.x, viewPos.y, viewPos.z);
		viewLight.InitLightDir(viewDir.x, viewDir.y, viewDir.z);
		GXLoadLightObjImm(viewLight, (GXLightID)(1 << numLights));
		numLights++;
		lightIndex++;
	}
	for (u32 i = numLights; i < 8; i++) {
		set.SelectLightObj(numLights, lightIndex);
		set.GetLightObj(numLights)->Disable();
		numLights++;
		lightIndex++;
	}
	return light;
}

extern "C" nw4r::g3d::LightSet fn_802AF8B0(WiiGsScene* scene, int index)
{
	return scene->mHead->GetLightSet(index);
}
