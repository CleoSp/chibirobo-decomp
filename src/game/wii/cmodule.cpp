#include "game/wii/cmodule.h"
#include "game/wii/mm.h"

// The Wii file has its functions in the opposite order of the GameCube's game/cmodule.cpp
// (Load, Unload, Print), and Print is empty.

/**
 * @note Address: 0x802C19B8
 * @note Size: 0x100
 */
BOOL CModule::Load(const char* path)
{
	// no rel on the disc counts as done, FALSE means still reading, call again
	if (mFile.ConvertPathToEntrynum(path) < 0) {
		return TRUE;
	}

	if (mFile.ReadEx(path, 0, 0)) {
		mFile.CloseHandle();

		OSModuleHeader* module = (OSModuleHeader*)mFile.mBuffer;
		void* bss              = NULL;
		if (module->bssSize != 0) {
			bss = mm::Alloc(OSRoundUp32B(module->bssSize), "(bss)");
			OSLink(&module->info, bss);
		} else {
			OSLink(&module->info, NULL);
		}
		mModule = module;
		mBss    = bss;

		if (mModule != NULL) {
			((CModuleProlog)mModule->prolog)(-1, 0, NULL);
		}
		return TRUE;
	}
	return FALSE;
}

/**
 * @note Address: 0x802C1AB8
 * @note Size: 0x80
 */
void CModule::Unload()
{
	if (IsLoaded()) {
		Epilog();
		OSUnlink(&mModule->info);
		if (mBss != NULL) {
			mm::Free(mBss);
		}
		mFile.Close();
		mModule = NULL;
		mBss    = NULL;
	}
}

/**
 * @note Address: 0x802C1B38
 * @note Size: 0x4
 */
void CModule::Print() const
{
}
