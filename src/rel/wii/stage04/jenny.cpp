#include "rel/wii/ana.h"
#include "rel/wii/trash.h"

extern "C" s32 Stage04_Init(s32 arg)
{
	InitAnas();
	InitTrash();
	return 1;
}

extern "C" s32 Stage04_Update(s32 arg)
{
	UpdateAnas(arg);
	UpdateTrash(arg);
	return 1;
}

extern "C" s32 Stage04_Draw(s32 arg)
{
	DrawAnas();
	DrawTrashStack();
	return 1;
}

extern "C" s32 Stage04_Exit(s32 arg)
{
	ExitAnas();
	ExitTrash();
	return 1;
}
