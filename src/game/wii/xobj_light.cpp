// the light object, 0x800C7C54-0x800C7CC4: XObjLight's overrides
#include "game/wii/xobj.h"

void XObjLight::InitializeObject()
{
	XObj::InitializeObject();
}

/**
 * @note Address: 0x800C7C58
 * @note Size: 0x30
 */
void XObjLight::ResetObjectState()
{
	m_9A8 = 0;
	for (int i = 0; i < 8; i++) {
		mLightIds[i] = -1;
	}
}

/**
 * @note Address: 0x800C7C88
 * @note Size: 0x2C
 */
BOOL XObjLight::LoadFromPlacement(const CoordInfo& info)
{
	return XObj::LoadFromPlacement(info) != FALSE;
}

void XObjLight::Release()
{
	XObj::Release();
}

/**
 * @note Address: 0x800C7CB8
 * @note Size: 0x4
 */
void XObjLight::UpdateObject(u32 frames)
{
}
