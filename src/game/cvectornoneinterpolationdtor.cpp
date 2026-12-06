#include "game/ccameraaction.h"
#include "PowerPC_EABI_Support/Runtime/MWCPlusLib.h"

void operator delete(void* object);
extern "C" void* fn_80009EC4(void* interp, s32 flags);
extern "C" {
extern void* __vt__24CVectorNoneInterpolation[];
}

// todo: weak copy
/**
 * @note Address: 0x80015B38
 * @note Size: 0x84
 */
extern "C" CVectorNoneInterpolation* fn_80015B38(CVectorNoneInterpolation* interp, s32 flags)
{
	if (interp != NULL) {
		*(void***)interp = __vt__24CVectorNoneInterpolation;
		__destroy_arr(interp->mAxes, (ConstructorDestructor*)fn_80009EC4, sizeof(CInterpolationNone), 3);
		interp->CInterfaceVectorInterpolation::~CInterfaceVectorInterpolation();
		if ((s16)flags > 0) {
			::operator delete(interp);
		}
	}
	return interp;
}

/**
 * @note Address: 0x80015BBC
 * @note Size: 0x98
 */
CCameraActionAreaExM::~CCameraActionAreaExM()
{
}
