#include "game/wii/cgame.h"
#include "game/wii/caminfo.h"
#include "game/wii/fighter.h"

namespace Car {
void Init(void);
}

static XObj* takiObj;

extern "C" void UpdateCars(u32 arg);
extern "C" void DrawCarHud(u32 arg);
extern "C" void RestoreDefaultCamera(void);
extern "C" void StartCars(void);
extern "C" void StartCarCamera(void);
extern "C" s32 RegisterCar(XObj* car, XObj* path, XObj* attached);
extern "C" s32 GetPlayerCarResult(void);
extern "C" s32 GetPlayerCarFrame(void);
extern "C" void Terminate(void);
extern "C" void SetCarParams(u8* data);
extern "C" void SetCarSoundCues(u8* data);

static inline CCameraActionScroll2* GetScrollCamera()
{
	return static_cast<CCameraActionScroll2*>(gGame.mCameraActions.mTable[CAMACTION_SCROLL2]);
}

// NONMATCHING: the game base, counter and object registers differ.
extern "C" s32 Stage02_Init(s32 arg)
{
	ClearFighterObjects();
	Car::Init();
	takiObj = NULL;
	for (s32 i = 0; takiObj == NULL && i < gGame.mXObjs.mObjectCount; i++) {
		XObj* obj = gGame.mXObjs.mObjects[i];
		if ((obj->mStatus.mFlags & 1) && obj->mCoord.mPlacement->mObjectId == 0x254) {
			takiObj = obj;
		}
	}
	return 1;
}

extern "C" s32 Stage02_Update(s32 arg)
{
	UpdateFighter(arg);
	UpdateCars(arg);
	if (takiObj != NULL) {
		if (takiObj->GetAnimId() == 0) {
			if (!IsWiiSfxPlaying(&gGame.mSound, 0x2C8)) {
				PlayWiiSoundEffect(&gGame.mSound, 0x2C8, 1.0f, 0.0f);
			}
			if (!IsWiiSfxPlaying(&gGame.mSound, 0x2C9)) {
				PlayWiiSoundEffect(&gGame.mSound, 0x2C9, 1.0f, 0.0f);
			}
			SetWiiSfxVolume(&gGame.mSound, 0x2C8, GetSoundVolumeAtPosition(&gGame.mSound, takiObj->GetPos(), 1), 0.0f);
			SetWiiSfxVolume(&gGame.mSound, 0x2C9, GetSoundVolumeAtPosition(&gGame.mSound, takiObj->GetPos(), 1), 0.0f);
		} else {
			StopWiiSfx(&gGame.mSound, 0x2C8, 0.0f);
			StopWiiSfx(&gGame.mSound, 0x2C9, 0.0f);
		}
	}
	return 1;
}

extern "C" s32 Stage02_Draw(s32 arg)
{
	DrawFighterStage();
	return 1;
}

extern "C" s32 Stage02_DrawEffects(s32 arg)
{
	DrawShots();
	return 1;
}

extern "C" s32 Stage02_DrawHud(s32 arg)
{
	DrawFighterHud();
	DrawCarHud(arg);
	return 1;
}

extern "C" s32 Stage02_Exit(s32 arg)
{
	EndFighter();
	RestoreDefaultCamera();
	InfoScrn_ApplyTimerHudCommand(&gGame.mInfoScrn, 0, 1);
	InfoScrn_HideTimer(&gGame.mInfoScrn);
	return 1;
}

extern "C" s32 CmdStartFighter(s32 cmd, s32 count, s32* args)
{
	XObj* objs[3];
	for (u32 j = 0; j < 3 && (s32)j - 1 < count; j++) {
		objs[j] = FindObj(args[j]);
	}
	StartFighter(objs[0], objs[1], objs[2]);
	return 0;
}

extern "C" s32 CmdAddMato(s32 cmd, s32 count, s32* args)
{
	for (s32 i = 0; i < count; i++) {
		AddMato(gGame.mXObjs.mObjects[args[i]], args[i]);
	}
	return 0;
}

extern "C" s32 CmdEndFighter(s32 cmd, s32 count, s32* args)
{
	EndFighter();
	return 0;
}

extern "C" s32 CmdSetFighterData(s32 cmd, s32 count, s32* args)
{
	switch (args[0]) {
	case 0:
		SetSpeedRateTable((u8*)args[1]);
		SetFighterParams((u8*)args[2]);
		if (count >= 4) {
			SetSoundCueTable((u8*)args[3]);
		}
		break;
	}
	return 0;
}

extern "C" s32 CmdQueryFighter(s32 cmd, s32 count, s32* args)
{
	s32 percent = GetFighterProgress() * 100.0f;
	u32 flag    = GetTimeLeft();
	switch (args[0]) {
	case 0:
		if (percent < 100 && flag != 0) {
			return 1;
		}
		return 0;
	case 1:
		return GetScore();
	case 2:
		return flag;
	case 3:
		return percent * 100;
	case 4:
		return TakeDestroyedMatoId();
	}
	if (args[0] == 0) {
		return GetFighterProgress() * 100.0f;
	}
	return 0;
}

extern "C" s32 CmdGetFighterEvent(s32 cmd, s32 count, s32* args)
{
	return GetShotEvent();
}

// NONMATCHING: two instructions of the first loop's set-up are scheduled differently.
extern "C" s32 CmdRegisterFighterLink(s32 cmd, s32 count, s32* args)
{
	XObj* objs[4];
	for (u32 i = 0; i < 4; i++) {
		objs[i] = NULL;
	}
	for (u32 i = 0; i < 4 && (s32)i - 1 < count; i++) {
		objs[i] = FindObj(args[i]);
	}
	InitPilotNwing(objs[0], objs[1], objs[2], objs[3]);
	return 0;
}

extern "C" s32 CmdShowFighterLowerPanel(s32 cmd, s32 count, s32* args)
{
	if (args[0] != 0) {
		ShowLowerPanel(true);
	} else {
		ShowLowerPanel(false);
	}
	return 0;
}

extern "C" s32 CmdShowFighterCenterPanel(s32 cmd, s32 count, s32* args)
{
	if (args[0] != 0) {
		ShowCenterPanel(true, args[1]);
	} else {
		ShowCenterPanel(false, 0);
	}
	return 0;
}

extern "C" s32 CmdSetJunkUnkoFlag(s32 cmd, s32 count, s32* args)
{
	if (args[0] != 0) {
		SetJunkUnkoFlag(1);
	} else {
		SetJunkUnkoFlag(0);
	}
	return 0;
}

extern "C" s32 Stage02_CmdAddObjFlagList(s32 cmd, s32 count, s32* args)
{
	for (s32 i = 0; i < count; i++) {
		GetScrollCamera()->AddHideObj(args[i]);
	}
	return 0;
}

extern "C" s32 Stage02_CmdClearObjFlagList(s32 cmd, s32 count, s32* args)
{
	GetScrollCamera()->ClearHideList();
	return 0;
}

// the group id stays unset
extern "C" s32 CmdSetCamInfo(s32 cmd, s32 count, s32* args)
{
	CamInfoData info;
	info.mEye[0]      = 0;
	info.mEye[1]      = 79300;
	info.mEye[2]      = 0;
	info.mInterest[0] = 1;
	info.mInterest[1] = 10000;
	info.mInterest[2] = 0;
	info.mFov         = 6000;
	GetScrollCamera()->SaveCamInfo(&info);
	return 0;
}

extern "C" s32 CmdClearCamInfo(s32 cmd, s32 count, s32* args)
{
	GetScrollCamera()->SaveCamInfo(NULL);
	return 0;
}

extern "C" s32 CmdRegisterCar(s32 cmd, s32 count, s32* args)
{
	XObj* attached = NULL;
	if (count >= 3) {
		attached = FindObj(args[2]);
	}
	return RegisterCar(FindObj(args[0]), FindObj(args[1]), attached);
}

extern "C" s32 CmdStartCars(s32 cmd, s32 count, s32* args)
{
	if (count == 0) {
		StartCars();
		return 0;
	}
	switch (args[0]) {
	case 1:
		StartCarCamera();
		break;
	}
	return 0;
}

extern "C" s32 CmdGetCarState(s32 cmd, s32 count, s32* args)
{
	if (count == 0) {
		return GetPlayerCarResult();
	}
	switch (args[0]) {
	case 1:
		return GetPlayerCarFrame();
	}
	return -1;
}

extern "C" s32 CmdTerminateCars(s32 cmd, s32 count, s32* args)
{
	Terminate();
	return 0;
}

extern "C" s32 CmdShowTimer(s32 cmd, s32 count, s32* args)
{
	if (args[0] != 0) {
		InfoScrn_ApplyTimerHudCommand(&gGame.mInfoScrn, 1, 1);
	} else {
		InfoScrn_ApplyTimerHudCommand(&gGame.mInfoScrn, 0, 1);
	}
	return 0;
}

extern "C" s32 CmdSetTimerRunning(s32 cmd, s32 count, s32* args)
{
	if (args[0] != 0) {
		InfoScrn_ShowTimer(&gGame.mInfoScrn);
	} else {
		InfoScrn_HideTimer(&gGame.mInfoScrn);
	}
	return 0;
}

extern "C" s32 CmdSetTimer(s32 cmd, s32 count, s32* args)
{
	InfoScrn_SetTimerHundredths(&gGame.mInfoScrn, args[0]);
	return 0;
}

extern "C" s32 CmdGetTimer(s32 cmd, s32 count, s32* args)
{
	return InfoScrn_GetTimerHundredths(&gGame.mInfoScrn);
}

extern "C" s32 CmdSetCarData(s32 cmd, s32 count, s32* args)
{
	SetCarParams((u8*)args[0]);
	if (count < 2) {
		return 0;
	}
	SetCarSoundCues((u8*)args[1]);
	return 0;
}
