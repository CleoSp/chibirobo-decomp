#include <global.h>
#include <dolphin/types.h>

extern void OSReport(const char*, ...);
extern void* (*sSynthMallocProc)(s32);
extern void (*sSynthFreeProc)(void*);

char sAudioHeapOverflow[] = "audio heap overflow. size = %u\n";
char sSynthSourceFile[] = "synth.c";
char sAudioAllocAssertion[] = "p";

/**
 * @note Address: 0x801EC2AC
 * @note Size: 0xC
 */
void HSD_AudioSetMallocFreeProc(void* (*mallocProc)(s32), void (*freeProc)(void*))
{
	sSynthMallocProc = mallocProc;
	sSynthFreeProc = freeProc;
}

/**
 * @note Address: 0x801EC2B8
 * @note Size: 0x6C
 */
void* HSD_AudioMalloc(u32 size)
{
	void* p = sSynthMallocProc(size);
	if (p == NULL) {
		OSReport(sAudioHeapOverflow, size);
		__assert(sSynthSourceFile, 174, sAudioAllocAssertion);
	}
	return p;
}
