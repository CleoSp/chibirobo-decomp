#include "game/cgame.h"
#include "game/evt.h"

extern "C" {
void SetCarParams(u8* params);
void SetCarSoundCues(u8* cues);
void Terminate();
s32 GetPlayerCarResult();
s32 GetPlayerCarFrame();
void StartCars();
void StartCarCamera();
s32 RegisterCar(XObj* car, XObj* model, XObj* optionalObject);
}

static XObj* FindCarObject(s16 id)
{
	void** objectList = &lbl_8025C400._5D080;
	return *objectList != NULL ? fn_8007F570(objectList, id) : NULL;
}

/**
 * @note Address: stage02 .text 0x6298
 * @note Size: 0x58
 */
extern "C" s32 CmdSetCarData(s32, s32 count, s32* args)
{
	SetCarParams(reinterpret_cast<u8*>(args[0]));
	if (count < 2) {
		return 0;
	}
	SetCarSoundCues(reinterpret_cast<u8*>(args[1]));
	return 0;
}

/**
 * @note Address: stage02 .text 0x62F0
 * @note Size: 0x24
 */
extern "C" s32 CmdTerminateCars(s32, s32, s32*)
{
	Terminate();
	return 0;
}

/**
 * @note Address: stage02 .text 0x6314
 * @note Size: 0x48
 */
extern "C" s32 CmdGetCarState(s32, s32 count, s32* args)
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

/**
 * @note Address: stage02 .text 0x635C
 * @note Size: 0x48
 */
extern "C" s32 CmdStartCars(s32, s32 count, s32* args)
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

/**
 * @note Address: stage02 .text 0x63A4
 * @note Size: 0xE0
 */
extern "C" s32 CmdRegisterCar(s32, s32 count, s32* args)
{
	XObj* optionalObject = NULL;
	if (count >= 3) {
		optionalObject = FindCarObject(args[2]);
	}
	return RegisterCar(FindCarObject(args[0]), FindCarObject(args[1]), optionalObject);
}
