#include "revolution/hw_regs.h"
#include "revolution/os/OSReset.h"

struct _GXRenderModeObj;

#include "Dolphin/os.h"
#include "Dolphin/gx.h"
#include "Dolphin/si.h"
#include "revolution/vi.h"
#include "revolution/sc.h"
#include "revolution/vi/vi3in1.h"

// Dolphin/os.h has no ASSERTMSGLINE; the release build compiles it out.
#ifndef ASSERTMSGLINE
#define ASSERTMSGLINE(line, cond, msg) ((void)0)
#endif

#define SET_VI_DISP_FIELD(line, reg, size, shift, val)                                                     \
	do {                                                                                                   \
		ASSERTMSGLINE(line, ((u32)(val) & ~((1u << (size)) - 1)) == 0, "VI: Register field out of range"); \
		(reg) = ((u32)(reg) & ~(((1u << (size)) - 1) << (shift))) | ((u32)(val) << (shift));               \
	} while (0)

// extern
extern DVDCommandBlock __DVDStopMotorCommandBlock;
int __OSSetVIForceDimming(BOOL isEnabled, u32 yShift, u32 xShift);
BOOL __DVDStopMotorAsync(DVDCommandBlock* block, DVDCBCallback callback);
void __DVDRestartMotor();

// the formats and modes the Wii's vi.h adds to the GameCube header's
#define VI_EXTRA 7
#define VI_HD720 8

#define VI_TVMODE_PAL_PROG     6
#define VI_TVMODE_MPAL_PROG    VI_TVMODE(VI_MPAL, VI_PROGRESSIVE)
#define VI_TVMODE_EURGB60_PROG VI_TVMODE(VI_EURGB60, VI_PROGRESSIVE)
#define VI_TVMODE_EXTRA_INT    VI_TVMODE(VI_EXTRA, VI_INTERLACE)
#define VI_TVMODE_EXTRA_DS     VI_TVMODE(VI_EXTRA, VI_NON_INTERLACE)
#define VI_TVMODE_EXTRA_PROG   VI_TVMODE(VI_EXTRA, VI_PROGRESSIVE)
#define VI_TVMODE_HD720_PROG   VI_TVMODE(VI_HD720, VI_PROGRESSIVE)

typedef enum _VITimeToDIM { VI_DM_DEFAULT = 0, VI_DM_10M, VI_DM_15M } VITimeToDIM;

const char* __VIVersion = "<< RVL_SDK - VI \trelease build: Sep 11 2008 17:33:38 (0x4199_60831) >>";

typedef struct {
	u8 equ;
	u16 acv;
	u16 prbOdd;
	u16 prbEven;
	u16 psbOdd;
	u16 psbEven;
	u8 bs1;
	u8 bs2;
	u8 bs3;
	u8 bs4;
	u16 be1;
	u16 be2;
	u16 be3;
	u16 be4;
	u16 nhlines;
	u16 hlw;
	u8 hsy;
	u8 hcs;
	u8 hce;
	u8 hbe640;
	u16 hbs640;
	u8 hbeCCIR656;
	u16 hbsCCIR656;
} VITiming;

typedef struct {
	u16 DispPosX;
	u16 DispPosY;
	u16 DispSizeX;
	u16 DispSizeY;
	u16 AdjustedDispPosX;
	u16 AdjustedDispPosY;
	u16 AdjustedDispSizeY;
	u16 AdjustedPanPosY;
	u16 AdjustedPanSizeY;
	u16 FBSizeX;
	u16 FBSizeY;
	u16 PanPosX;
	u16 PanPosY;
	u16 PanSizeX;
	u16 PanSizeY;
	VIXFBMode FBMode;
	u32 nonInter;
	u32 tv;
	u8 wordPerLine;
	u8 std;
	u8 wpl;
	u32 bufAddr;
	u32 tfbb;
	u32 bfbb;
	u8 xof;
	BOOL black;
	BOOL threeD;
	u32 rbufAddr;
	u32 rtfbb;
	u32 rbfbb;
	VITiming* timing;
} VIConfig;

// in the order of the retail .sbss: the variables with an initializer first, the others after them backwards
// (volatile where the SDK declares it: the retrace handler shares this state with its callers)
static BOOL IsInitialized                  = FALSE;
static volatile u32 vsync_timing_err_cnt   = 0;
static volatile u32 vsync_timing_test_flag = 0;
static volatile BOOL __VIDimming_All_Clear = FALSE;
static vu32 THD_TIME_TO_DIMMING            = 0;
static vu32 NEW_TIME_TO_DIMMING            = 0;
static vu32 THD_TIME_TO_DVD_STOP           = 0;
static vu32 _gIdleCount_dimming            = 0;
static vu32 _gIdleCount_dvd                = 0;
static volatile BOOL __VIDimmingState      = FALSE;
static void (*PositionCallback)(s16, s16)  = NULL;
static s16 displayOffsetH                  = 0;
static s16 displayOffsetV                  = 0;
static volatile u32 changeMode             = 0;
static volatile u64 changed                = 0;
static volatile u32 shdwChangeMode         = 0;
static volatile u64 shdwChanged            = 0;
static u32 FBSet                           = 0;
static VITiming* timingExtra               = NULL;

static volatile u32 retraceCount;
static volatile u32 flushFlag;
static volatile u32 flushFlag3in1;
static volatile BOOL __VIDimmingFlag_Enable;
static volatile BOOL __VIDVDStopFlag_Enable;
static volatile VITimeToDIM g_current_time_to_dim;
static vu32 __VIDimmingFlag_RF_IDLE;
static vu32 __VIDimmingFlag_SI_IDLE;
static OSThreadQueue retraceQueue;
static void (*PreCB)(u32);
static void (*PostCB)(u32);
static u32 encoderType;
static VITiming* CurrTiming;
static u32 CurrTvMode;
static u32 NextBufAddr;
static u32 CurrBufAddr;

static u16 shdwRegs[59];
static u16 regs[59];
static VIConfig HorVer;
static vu32 __VIDimmingFlag_DEV_IDLE[10];

// Register zero occupies the most significant bit so cntlzd gives the index.
#define VI_REG_BIT(index)   ((u64)1 << (63 - (index)))
#define MARK_CHANGED(index) (changed |= VI_REG_BIT(index))

#define VI_DISP_ENABLE        0x0001
#define VI_DISP_RESET         0x0002
#define VI_DISP_NON_INTERLACE 0x0004
#define VI_DISP_INT_ENABLE    0x1000
#define VI_DISP_INT_PENDING   0x8000
#define VI_POSITION_MASK      0x07FF
#define VI_HSCALE_ENABLE      0x1000

static VITiming timing[11]
    = { { 6, 240, 24, 25, 3, 2, 12, 13, 12, 13, 520, 519, 520, 519, 525, 429, 64, 71, 105, 162, 373, 122, 412 },
	    { 6, 240, 24, 24, 4, 4, 12, 12, 12, 12, 520, 520, 520, 520, 526, 429, 64, 71, 105, 162, 373, 122, 412 },
	    { 5, 287, 35, 36, 1, 0, 13, 12, 11, 10, 619, 618, 617, 620, 625, 432, 64, 75, 106, 172, 380, 133, 420 },
	    { 5, 287, 33, 33, 2, 2, 13, 11, 13, 11, 619, 621, 619, 621, 624, 432, 64, 75, 106, 172, 380, 133, 420 },
	    { 6, 240, 24, 25, 3, 2, 16, 15, 14, 13, 518, 517, 516, 519, 525, 429, 64, 78, 112, 162, 373, 122, 412 },
	    { 6, 240, 24, 24, 4, 4, 16, 14, 16, 14, 518, 520, 518, 520, 526, 429, 64, 78, 112, 162, 373, 122, 412 },
	    { 12, 480, 48, 48, 6, 6, 24, 24, 24, 24, 1038, 1038, 1038, 1038, 1050, 429, 64, 71, 105, 162, 373, 122, 412 },
	    { 12, 480, 44, 44, 10, 10, 24, 24, 24, 24, 1038, 1038, 1038, 1038, 1050, 429, 64, 71, 105, 168, 379, 122, 412 },
	    { 6, 241, 24, 25, 1, 0, 12, 13, 12, 13, 520, 519, 520, 519, 525, 429, 64, 71, 105, 159, 370, 122, 412 },
	    { 12, 480, 48, 48, 6, 6, 24, 24, 24, 24, 1038, 1038, 1038, 1038, 1050, 429, 64, 71, 105, 180, 391, 122, 412 },
	    { 10, 576, 62, 62, 6, 6, 20, 20, 20, 20, 1240, 1240, 1240, 1240, 1250, 432, 64, 75, 106, 172, 380, 122, 412 } };

static u16 taps[25] = { 0x01F0, 0x01DC, 0x01AE, 0x0174, 0x0129, 0x00DB, 0x008E, 0x0046, 0x000C, 0x00E2, 0x00CB, 0x00C0, 0x00C4,
	                    0x00CF, 0x00DE, 0x00EC, 0x00FC, 0x0008, 0x000F, 0x0013, 0x0013, 0x000F, 0x000C, 0x0008, 0x0001 };

GXRenderModeObj GXPal528Prog = { 6,
	                             640,
	                             528,
	                             528,
	                             40,
	                             23,
	                             640,
	                             528,
	                             0,
	                             0,
	                             0,
	                             { 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6 },
	                             { 0, 0, 21, 22, 21, 0, 0 } };

GXRenderModeObj GXPal528ProgSoft = { 6,
	                                 640,
	                                 528,
	                                 528,
	                                 40,
	                                 23,
	                                 640,
	                                 528,
	                                 0,
	                                 0,
	                                 0,
	                                 { 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6 },
	                                 { 8, 8, 10, 12, 10, 8, 8 } };

GXRenderModeObj GXPal524ProgAa = { 6,
	                               640,
	                               264,
	                               524,
	                               40,
	                               23,
	                               640,
	                               524,
	                               0,
	                               0,
	                               1,
	                               { 3, 2, 9, 6, 3, 10, 3, 2, 9, 6, 3, 10, 9, 2, 3, 6, 9, 10, 9, 2, 3, 6, 9, 10 },
	                               { 4, 8, 12, 16, 12, 8, 4 } };

static BOOL OnShutdown(BOOL final, u32 event);
static OSShutdownFunctionInfo ShutdownFunctionInfo = { OnShutdown, 127 };

// prototypes
static u32 getCurrentFieldEvenOdd(void);
void __VIDisplayPositionToXY(u32 hct, u32 vct, s16* x, s16* y);
static void GetCurrentDisplayPosition(u32* hct, u32* vct);

static BOOL OnShutdown(BOOL final, u32 event)
{
	BOOL retval;
	static BOOL first = TRUE;
	static u32 count;

	if (final == FALSE) {
		switch (event) {
		case 3:
		case 1:
		case 2:
			if (first) {
				__VIRequestRGBMode();
				VIFlush();
				count  = retraceCount;
				first  = FALSE;
				retval = FALSE;
			} else {
				if (count == retraceCount) {
					retval = FALSE;
				} else {
					retval = TRUE;
				}
			}
			break;
		case 4:
		case 0:
		case 6:
		case 5:
			__VISetGamma1_0();
			retval = TRUE;
			break;
		}
	} else {
		retval = TRUE;
	}

	return retval;
}

static s32 cntlzd(u64 bit)
{
	u32 hi;
	u32 lo;
	s32 value;

	hi    = bit >> 32;
	lo    = bit & 0xFFFFFFFF;
	value = __cntlzw(hi);
	if (value < 32) {
		return value;
	}
	return __cntlzw(lo) + 32;
}

static int VISetRegs(void)
{
	s32 regIndex;

	if (shdwChangeMode != 1 || getCurrentFieldEvenOdd() != 0) {
		while (shdwChanged != 0) {
			regIndex           = cntlzd(shdwChanged);
			__VIRegs[regIndex] = shdwRegs[regIndex];
			shdwChanged &= ~VI_REG_BIT(regIndex);
		}

		shdwChangeMode = 0;
		CurrTiming     = HorVer.timing;
		CurrTvMode     = HorVer.tv;
		CurrBufAddr    = NextBufAddr;
		return 1;
	}

	return 0;
}

static void __VIRetraceHandler(__OSInterrupt unused, OSContext* context)
{
	OSContext exceptionContext;
	u16 reg;
	u32 inter = 0;
	u32 regIndex;
	static u32 old_dtvStatus               = 999;
	static u32 old_tvtype                  = 999;
	u32 now_dtvStatus                      = 0;
	u32 now_tvtype                         = 0;
	static BOOL __VIDimmingFlag_Enable_old = TRUE;
	static BOOL __VIDVDStopFlag_Enable_old = TRUE;
	u32 i;
	static u32 DimmingON_Pending  = 0;
	static u32 DimmingOFF_Pending = 0;

	reg = __VIRegs[VI_DISP_INT_0];
	if (reg & VI_DISP_INT_PENDING) {
		__VIRegs[VI_DISP_INT_0] = reg & ~VI_DISP_INT_PENDING;
		inter |= 1;
	}
	reg = __VIRegs[VI_DISP_INT_1];
	if (reg & VI_DISP_INT_PENDING) {
		__VIRegs[VI_DISP_INT_1] = reg & ~VI_DISP_INT_PENDING;
		inter |= 2;
	}
	reg = __VIRegs[VI_DISP_INT_2];
	if (reg & VI_DISP_INT_PENDING) {
		__VIRegs[VI_DISP_INT_2] = reg & ~VI_DISP_INT_PENDING;
		inter |= 4;
	}
	reg = __VIRegs[VI_DISP_INT_3];
	if (reg & VI_DISP_INT_PENDING) {
		__VIRegs[VI_DISP_INT_3] = reg & ~VI_DISP_INT_PENDING;
		inter |= 8;
	}
	reg = __VIRegs[VI_DISP_INT_3];

	if ((inter & 4) || (inter & 8)) {
		OSClearContext(&exceptionContext);
		OSSetCurrentContext(&exceptionContext);

		if (PositionCallback != 0) {
			s16 x, y;
			__VIGetCurrentPosition(&x, &y);
			(*PositionCallback)(x, y);
		}

		OSClearContext(&exceptionContext);
		OSSetCurrentContext(context);
		return;
	}

	retraceCount += 1;
	OSClearContext(&exceptionContext);
	OSSetCurrentContext(&exceptionContext);

	if (PreCB) {
		PreCB(retraceCount);
	}

	if (vsync_timing_test_flag) {
		u32 hcount, vcount;

		GetCurrentDisplayPosition(&hcount, &vcount);

		if (!((vcount == 1) || (vcount == (CurrTiming->nhlines / 2 + 1)))) {
			vsync_timing_err_cnt++;
		}
	}

	if (flushFlag != 0) {
		if (VISetRegs() != 0) {
			flushFlag = 0;
			SIRefreshSamplingRate();
		}
	}

	now_dtvStatus = VIGetDTVStatus();
	if (now_dtvStatus != old_dtvStatus) {
		__VISetYUVSEL(now_dtvStatus);
	}

	old_dtvStatus = now_dtvStatus;
	now_tvtype    = VIGetTvFormat();

	if (now_tvtype != old_tvtype) {
		if (now_tvtype == VI_EURGB60) {
			__VISetFilter4EURGB60(TRUE);
		} else {
			__VISetFilter4EURGB60(FALSE);
		}

		switch (now_tvtype) {
		case VI_PAL:
			switch (g_current_time_to_dim) {
			case VI_DM_10M:
				NEW_TIME_TO_DIMMING = 30000;
				break;
			case VI_DM_15M:
				NEW_TIME_TO_DIMMING = 45000;
				break;
			default:
				NEW_TIME_TO_DIMMING = 15000;
				break;
			}
			THD_TIME_TO_DVD_STOP = 90000;
			break;
		default:
			switch (g_current_time_to_dim) {
			case VI_DM_10M:
				NEW_TIME_TO_DIMMING = 36000;
				break;
			case VI_DM_15M:
				NEW_TIME_TO_DIMMING = 54000;
				break;
			default:
				NEW_TIME_TO_DIMMING = 18000;
				break;
			}
			THD_TIME_TO_DVD_STOP = 108000;
			break;
		}

		_gIdleCount_dimming = 0;
		_gIdleCount_dvd     = 0;
	}

	old_tvtype = now_tvtype;

	if (flushFlag3in1) {
		while (__VI3in1Changed) {
			regIndex = (u32)__cntlzw(__VI3in1Changed);
			regIndex = (u32)(1 << (31 - regIndex));

			switch (regIndex) {
			case VI_3IN1_CGMS:
				__VISetCGMS();
				break;
			case VI_3IN1_WSS:
				__VISetWSS();
				break;
			case VI_3IN1_CC:
				__VISetClosedCaption();
				break;
			case VI_3IN1_MACROVISION:
				__VISetMacrovision();
				break;
			case VI_3IN1_GAMMA:
				__VISetGamma();
				break;
			case VI_3IN1_TRAP_FILTER:
				__VISetTrapFilter();
				break;
			case VI_3IN1_OVERDRIVE:
				__VISetRGBOverDrive();
				break;
			case VI_3IN1_RGB:
				__VISetRGBModeImm();
				break;
			}

			__VI3in1Changed &= ~regIndex;
		}

		flushFlag3in1 = 0;
	}

	if (PostCB) {
		OSClearContext(&exceptionContext);
		PostCB(retraceCount);
	}

	OSWakeupThread(&retraceQueue);
	OSClearContext(&exceptionContext);
	OSSetCurrentContext(context);

	if (__VIDimming_All_Clear == TRUE) {
		if (__OSSetVIForceDimming(FALSE, 0, 0) == TRUE) {
			__VIDimming_All_Clear = FALSE;
			_gIdleCount_dimming   = 0;
		}
	}

	for (i = 0; i < 10; i++) {
		if (__VIDimmingFlag_DEV_IDLE[i] == 0) {
			__VIDimmingFlag_DEV_IDLE[0] = 0;
			break;
		}
	}

	if (__VIDimmingFlag_RF_IDLE && __VIDimmingFlag_SI_IDLE && __VIDimmingFlag_DEV_IDLE[0]) {
		if ((__VIDimmingFlag_Enable == TRUE) && (_gIdleCount_dimming < 0xFFFFFFFF)) {
			_gIdleCount_dimming++;
		}

		if ((__VIDVDStopFlag_Enable == TRUE) && (_gIdleCount_dvd < 0xFFFFFFFF)) {
			_gIdleCount_dvd++;
		}
	} else {
		if (_gIdleCount_dimming >= THD_TIME_TO_DIMMING) {
			DimmingOFF_Pending = 1;
		}
		if (_gIdleCount_dvd >= THD_TIME_TO_DVD_STOP) {
			__DVDRestartMotor();
		}

		_gIdleCount_dimming = 0;
		_gIdleCount_dvd     = 0;
		THD_TIME_TO_DIMMING = NEW_TIME_TO_DIMMING;
	}

	if (__VIDimmingFlag_Enable_old != __VIDimmingFlag_Enable) {
		if (__VIDimmingFlag_Enable == FALSE) {
			if (_gIdleCount_dimming >= THD_TIME_TO_DIMMING) {
				DimmingOFF_Pending = 1;
			}
		}

		_gIdleCount_dimming = 0;
		THD_TIME_TO_DIMMING = NEW_TIME_TO_DIMMING;
	}

	if (_gIdleCount_dimming == THD_TIME_TO_DIMMING) {
		DimmingON_Pending = 1;
	}

	if (DimmingOFF_Pending) {
		if (__OSSetVIForceDimming(FALSE, 2, 2) == TRUE) {
			DimmingOFF_Pending = 0;
			__VIDimmingState   = FALSE;
		}
	}

	if (DimmingON_Pending) {
		if (__OSSetVIForceDimming(TRUE, 2, 2) == TRUE) {
			DimmingON_Pending = 0;
			__VIDimmingState  = TRUE;
		}
	}

	if (__VIDVDStopFlag_Enable_old != __VIDVDStopFlag_Enable) {
		if (__VIDVDStopFlag_Enable == FALSE) {
			if (_gIdleCount_dvd >= THD_TIME_TO_DVD_STOP) {
				__DVDRestartMotor();
			}
		}
		_gIdleCount_dvd = 0;
	}

	if (_gIdleCount_dvd == THD_TIME_TO_DVD_STOP) {
		__DVDStopMotorAsync(&__DVDStopMotorCommandBlock, NULL);
	}

	__VIDimmingFlag_RF_IDLE = 1;
	__VIDimmingFlag_SI_IDLE = 1;

	for (i = 0; i < 10; i++) {
		__VIDimmingFlag_DEV_IDLE[i] = 1;
	}

	__VIDimmingFlag_Enable_old = __VIDimmingFlag_Enable;
	__VIDVDStopFlag_Enable_old = __VIDVDStopFlag_Enable;

	if ((NEW_TIME_TO_DIMMING > _gIdleCount_dimming) && (__VIDimmingState == FALSE)) {
		THD_TIME_TO_DIMMING = NEW_TIME_TO_DIMMING;
	}
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback cb)
{
	BOOL enabled;
	VIRetraceCallback oldcb;

	oldcb   = PreCB;
	enabled = OSDisableInterrupts();
	PreCB   = cb;
	OSRestoreInterrupts(enabled);
	return oldcb;
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback cb)
{
	BOOL enabled;
	VIRetraceCallback oldcb;

	oldcb   = PostCB;
	enabled = OSDisableInterrupts();
	PostCB  = cb;
	OSRestoreInterrupts(enabled);
	return oldcb;
}

static VITiming* getTiming(VITVMode mode)
{
	switch (mode) {
	case VI_TVMODE_NTSC_INT:
		return &timing[0];
	case VI_TVMODE_NTSC_DS:
		return &timing[1];
	case VI_TVMODE_PAL_INT:
		return &timing[2];
	case VI_TVMODE_PAL_DS:
		return &timing[3];
	case VI_TVMODE_EURGB60_INT:
		return &timing[0];
	case VI_TVMODE_EURGB60_DS:
		return &timing[1];
	case VI_TVMODE_MPAL_INT:
		return &timing[4];
	case VI_TVMODE_MPAL_DS:
		return &timing[5];
	case VI_TVMODE_NTSC_PROG:
	case VI_TVMODE_MPAL_PROG:
	case VI_TVMODE_EURGB60_PROG:
		return &timing[6];
	case VI_TVMODE_NTSC_3D:
		return &timing[7];
	case VI_TVMODE_DEBUG_PAL_INT:
		return &timing[2];
	case VI_TVMODE_DEBUG_PAL_DS:
		return &timing[3];
	case VI_TVMODE_GCA_INT:
		return &timing[8];
	case VI_TVMODE_GCA_PROG:
		return &timing[9];
	case VI_TVMODE_PAL_PROG:
		return &timing[10];
	case VI_TVMODE_EXTRA_INT:
	case VI_TVMODE_EXTRA_DS:
	case VI_TVMODE_EXTRA_PROG:
	case VI_TVMODE_HD720_PROG:
		return timingExtra;
	default:
		return NULL;
	}
}

void __VIInit(VITVMode mode)
{
	VITiming* tm;
	u32 nonInter;
	u32 tv;
	u32 tvForReg;
	volatile u32 resetWait;
	u16 hct;
	u16 vct;

	nonInter                        = mode & 3;
	tv                              = (u32)mode >> 2;
	*(u32*)OSPhysicalToCached(0xCC) = tv;

	tm                       = getTiming(mode);
	__VIRegs[VI_DISP_CONFIG] = VI_DISP_RESET;

	// Hold the display controller in reset before programming the timing.
	for (resetWait = 0; resetWait < 1000; resetWait++) { }

	__VIRegs[VI_DISP_CONFIG]     = 0;
	__VIRegs[VI_HORIZ_TIMING_0U] = (u32)tm->hlw;
	__VIRegs[VI_HORIZ_TIMING_0L] = tm->hce | (tm->hcs << 8);
	__VIRegs[VI_HORIZ_TIMING_1U] = tm->hsy | ((tm->hbe640 & 0x1FF) << 7);
	__VIRegs[VI_HORIZ_TIMING_1L] = (tm->hbe640 >> 9) | ((tm->hbs640 & 0xFFFF) << 1);

	if (encoderType == 0) {
		__VIRegs[0x39] = tm->hbeCCIR656 | 0x8000;
		__VIRegs[0x3A] = (u32)tm->hbsCCIR656;
	}

	__VIRegs[VI_VERT_TIMING]        = (u32)tm->equ;
	__VIRegs[VI_VERT_TIMING_ODD_U]  = (u32)(tm->prbOdd + (tm->acv * 2) - 2);
	__VIRegs[VI_VERT_TIMING_ODD]    = (u32)(tm->psbOdd + 2);
	__VIRegs[VI_VERT_TIMING_EVEN_U] = (u32)(tm->prbEven + (tm->acv * 2) - 2);
	__VIRegs[VI_VERT_TIMING_EVEN]   = (u32)(tm->psbEven + 2);
	__VIRegs[VI_BBI_ODD_U]          = tm->bs1 | (tm->be1 << 5);
	__VIRegs[VI_BBI_ODD]            = tm->bs3 | (tm->be3 << 5);
	__VIRegs[VI_BBI_EVEN_U]         = tm->bs2 | (tm->be2 << 5);
	__VIRegs[VI_BBI_EVEN]           = tm->bs4 | (tm->be4 << 5);
	__VIRegs[VI_HSW]                = 0x2828;
	__VIRegs[VI_DISP_INT_1U]        = 1;
	__VIRegs[VI_DISP_INT_1]         = VI_DISP_INT_ENABLE | 1;
	hct                             = tm->hlw + 1;
	vct                             = (tm->nhlines / 2) + 1;
	__VIRegs[VI_DISP_INT_0U]        = (u16)(u32)hct;
	__VIRegs[VI_DISP_INT_0]         = vct | VI_DISP_INT_ENABLE;

	switch (tv) {
	case 1:
	case 2:
	case 3:
		tvForReg = tv;
		break;
	default:
		tvForReg = 0;
	}

	if (nonInter == VI_INTERLACE || nonInter == VI_NON_INTERLACE) {
		__VIRegs[VI_DISP_CONFIG] = ((nonInter << 2) & VI_DISP_NON_INTERLACE) | VI_DISP_ENABLE | (tvForReg << 8);
		__VIRegs[VI_CLOCK_SEL]   = 0;
		return;
	}

	__VIRegs[VI_DISP_CONFIG] = (tvForReg << 8) | VI_DISP_NON_INTERLACE | VI_DISP_ENABLE;
	__VIRegs[VI_CLOCK_SEL]   = 1;
}

#define CLAMP(val, min, max) ((val) > (max) ? (max) : (val) < (min) ? (min) : (val))

static void AdjustPosition(u16 acv)
{
	s32 coeff;
	s32 frac;

	HorVer.AdjustedDispPosX  = CLAMP((s16)HorVer.DispPosX + displayOffsetH, 0, 0x2D0 - HorVer.DispSizeX);
	coeff                    = (HorVer.FBMode == VI_XFBMODE_SF) ? 2 : 1;
	frac                     = HorVer.DispPosY & 1;
	HorVer.AdjustedDispPosY  = MAX((s16)HorVer.DispPosY + displayOffsetV, frac);
	HorVer.AdjustedDispSizeY = HorVer.DispSizeY + MIN((s16)HorVer.DispPosY + displayOffsetV - frac, 0)
	                         - MAX((s16)HorVer.DispPosY + (s16)HorVer.DispSizeY + displayOffsetV - (((s16)acv * 2) - frac), 0);
	HorVer.AdjustedPanPosY  = HorVer.PanPosY - (MIN((s16)HorVer.DispPosY + displayOffsetV - frac, 0) / coeff);
	HorVer.AdjustedPanSizeY = HorVer.PanSizeY + (MIN((s16)HorVer.DispPosY + displayOffsetV - frac, 0) / coeff)
	                        - (MAX((s16)HorVer.DispPosY + (s16)HorVer.DispSizeY + displayOffsetV - (((s16)acv * 2) - frac), 0) / coeff);
}

static void ImportAdjustingValues(void)
{
	displayOffsetH = SCGetDisplayOffsetH();
	displayOffsetV = 0;
}

BOOL VIEnableDimming(BOOL enable);
BOOL VIEnableDVDStopMotor(BOOL enable);

void VIInit(void)
{
	u16 dispCfg;
	u32 value;
	u32 tv;
	u32 tvInBootrom;

	if (IsInitialized) {
		return;
	}

	OSRegisterVersion(__VIVersion);
	IsInitialized = TRUE;

	if (!(__VIRegs[VI_DISP_CONFIG] & VI_DISP_ENABLE)) {
		__VIInit(VI_TVMODE_NTSC_INT);
	}

	retraceCount   = 0;
	changed        = 0;
	shdwChanged    = 0;
	changeMode     = 0;
	shdwChangeMode = 0;
	flushFlag      = 0;
	flushFlag3in1  = 0;

	__VIRegs[VI_FCT_0U] = taps[0] | ((taps[1] & 0x3F) << 10);
	__VIRegs[VI_FCT_0]  = (taps[1] >> 6) | (taps[2] << 4);
	__VIRegs[VI_FCT_1U] = taps[3] | ((taps[4] & 0x3F) << 10);
	__VIRegs[VI_FCT_1]  = (taps[4] >> 6) | (taps[5] << 4);
	__VIRegs[VI_FCT_2U] = taps[6] | ((taps[7] & 0x3F) << 10);
	__VIRegs[VI_FCT_2]  = (taps[7] >> 6) | (taps[8] << 4);
	__VIRegs[VI_FCT_3U] = taps[9] | (taps[10] << 8);
	__VIRegs[VI_FCT_3]  = taps[11] | (taps[12] << 8);
	__VIRegs[VI_FCT_4U] = taps[13] | (taps[14] << 8);
	__VIRegs[VI_FCT_4]  = taps[15] | (taps[16] << 8);
	__VIRegs[VI_FCT_5U] = taps[17] | (taps[18] << 8);
	__VIRegs[VI_FCT_5]  = taps[19] | (taps[20] << 8);
	__VIRegs[VI_FCT_6U] = taps[21] | (taps[22] << 8);
	__VIRegs[VI_FCT_6]  = taps[23] | (taps[24] << 8);
	__VIRegs[VI_WIDTH]  = 0x280;
	ImportAdjustingValues();

	tvInBootrom     = *(u32*)OSPhysicalToCached(0xCC);
	dispCfg         = __VIRegs[VI_DISP_CONFIG];
	HorVer.nonInter = VIGetScanMode();
	HorVer.tv       = ((u32)(dispCfg) & 0x300) >> 8;

	if (tvInBootrom == VI_EURGB60 || (tvInBootrom == VI_PAL && HorVer.tv == VI_NTSC)) {
		HorVer.tv = VI_EURGB60;
	}

	tv                   = (HorVer.tv == 3) ? 0 : HorVer.tv;
	HorVer.timing        = getTiming((tv << 2) + HorVer.nonInter);
	regs[VI_DISP_CONFIG] = dispCfg;

	CurrTiming = HorVer.timing;
	CurrTvMode = HorVer.tv;

	HorVer.DispSizeX = 640;
	HorVer.DispSizeY = CurrTiming->acv * 2;
	HorVer.DispPosX  = (720 - HorVer.DispSizeX) / 2;
	HorVer.DispPosY  = 0;
	AdjustPosition(CurrTiming->acv);
	HorVer.FBSizeX  = 640;
	HorVer.FBSizeY  = CurrTiming->acv * 2;
	HorVer.PanPosX  = 0;
	HorVer.PanPosY  = 0;
	HorVer.PanSizeX = 640;
	HorVer.PanSizeY = CurrTiming->acv * 2;
	HorVer.FBMode   = VI_XFBMODE_SF;

	HorVer.wordPerLine = 40;
	HorVer.std         = 40;
	HorVer.wpl         = 40;
	HorVer.xof         = 0;
	HorVer.black       = 1;
	HorVer.threeD      = 0;
	OSInitThreadQueue(&retraceQueue);

	value                   = __VIRegs[VI_DISP_INT_0];
	value                   = (((u32)(value)) & ~0x00008000) | (((u32)(0)) << 15);
	__VIRegs[VI_DISP_INT_0] = (u16)value;

	value                   = __VIRegs[VI_DISP_INT_1];
	value                   = (((u32)(value)) & ~0x00008000) | (((u32)(0)) << 15);
	__VIRegs[VI_DISP_INT_1] = (u16)value;

	PreCB  = NULL;
	PostCB = NULL;
	__OSSetInterruptHandler(__OS_INTERRUPT_PI_VI, __VIRetraceHandler);
	__OSUnmaskInterrupts(OS_INTERRUPTMASK_PI_VI);
	OSRegisterShutdownFunction(&ShutdownFunctionInfo);

	switch (VIGetTvFormat()) {
	case VI_PAL:
		THD_TIME_TO_DIMMING  = 15000;
		NEW_TIME_TO_DIMMING  = 15000;
		THD_TIME_TO_DVD_STOP = 90000;
		break;
	default:
		THD_TIME_TO_DIMMING  = 18000;
		NEW_TIME_TO_DIMMING  = 18000;
		THD_TIME_TO_DVD_STOP = 108000;
		break;
	}

	_gIdleCount_dimming   = 0;
	_gIdleCount_dvd       = 0;
	g_current_time_to_dim = VI_DM_DEFAULT;
	__VIDimming_All_Clear = TRUE;
	__VIDimmingState      = FALSE;
	VIEnableDimming(TRUE);

	VIEnableDVDStopMotor(FALSE);
	__VIInit3in1();
}

void VIWaitForRetrace(void)
{
	BOOL enabled;
	u32 count;

	enabled = OSDisableInterrupts();
	count   = retraceCount;
	do {
		OSSleepThread(&retraceQueue);
	} while (count == retraceCount);
	OSRestoreInterrupts(enabled);
}

static void setInterruptRegs(VITiming* tm)
{
	u16 hct, vct;
	u16 oddHalfLine;

	vct         = tm->nhlines / 2;
	oddHalfLine = tm->nhlines % 2;
	if (oddHalfLine != 0) {
		hct = tm->hlw;
	} else {
		hct = 0;
	}
	vct++;
	hct++;
	regs[VI_DISP_INT_0U] = (u32)hct;
	MARK_CHANGED(VI_DISP_INT_0U);
	regs[VI_DISP_INT_0] = vct | VI_DISP_INT_ENABLE;
	MARK_CHANGED(VI_DISP_INT_0);
}

static void setPicConfig(u16 fbSizeX, VIXFBMode xfbMode, u16 panPosX, u16 panSizeX, u8* wordPerLine, u8* std, u8* wpl, u8* xof)
{
	*wordPerLine = (fbSizeX + 15) / 16;
	*std         = (xfbMode == VI_XFBMODE_SF) ? *wordPerLine : (u8)(*wordPerLine * 2);
	*xof         = panPosX % 16;
	*wpl         = (*xof + panSizeX + 15) / 16;
	regs[VI_HSW] = *std | (*wpl << 8);
	MARK_CHANGED(VI_HSW);
}

static void setBBIntervalRegs(VITiming* tm)
{
	u16 val;

	val                = tm->bs1 | (tm->be1 << 5);
	regs[VI_BBI_ODD_U] = val;
	MARK_CHANGED(VI_BBI_ODD_U);

	val              = tm->bs3 | (tm->be3 << 5);
	regs[VI_BBI_ODD] = val;
	MARK_CHANGED(VI_BBI_ODD);

	val                 = tm->bs2 | (tm->be2 << 5);
	regs[VI_BBI_EVEN_U] = val;
	MARK_CHANGED(VI_BBI_EVEN_U);

	val               = tm->bs4 | (tm->be4 << 5);
	regs[VI_BBI_EVEN] = val;
	MARK_CHANGED(VI_BBI_EVEN);
}

static void setScalingRegs(u16 panSizeX, u16 dispSizeX, BOOL threeD)
{
	u32 scale;

	panSizeX = threeD ? (panSizeX << 1) : panSizeX;
	if (panSizeX < dispSizeX) {
		scale        = (u32)(dispSizeX + (panSizeX << 8) - 1) / dispSizeX;
		regs[VI_HSR] = scale | VI_HSCALE_ENABLE;
		MARK_CHANGED(VI_HSR);
		regs[VI_WIDTH] = (u32)panSizeX;
		MARK_CHANGED(VI_WIDTH);
	} else {
		regs[VI_HSR] = 0x100;
		MARK_CHANGED(VI_HSR);
	}
}

static void calcFbbs(u32 bufAddr, u16 panPosX, u16 panPosY, u8 wordPerLine, VIXFBMode xfbMode, u16 dispPosY, u32* tfbb, u32* bfbb)
{
	u32 bytesPerLine;
	u32 xoffInWords;
	u32 tmp;

	xoffInWords  = (panPosX & ~0xF) >> 4;
	bytesPerLine = (wordPerLine & 0xFF) << 5;
	*tfbb        = bufAddr + (xoffInWords << 5) + (bytesPerLine * panPosY);
	*bfbb        = (xfbMode == VI_XFBMODE_SF) ? *tfbb : *tfbb + bytesPerLine;
	if (dispPosY % 2 == 1) {
		tmp   = *tfbb;
		*tfbb = *bfbb;
		*bfbb = tmp;
	}
	*tfbb &= 0x3FFFFFFF;
	*bfbb &= 0x3FFFFFFF;
}

static void setFbbRegs(VIConfig* HorVer, u32* tfbb, u32* bfbb, u32* rtfbb, u32* rbfbb)
{
	u32 shifted;

	calcFbbs(HorVer->bufAddr, HorVer->PanPosX, HorVer->AdjustedPanPosY, HorVer->wordPerLine, HorVer->FBMode, HorVer->AdjustedDispPosY, tfbb,
	         bfbb);
	if (HorVer->threeD) {
		calcFbbs(HorVer->rbufAddr, HorVer->PanPosX, HorVer->AdjustedPanPosY, HorVer->wordPerLine, HorVer->FBMode, HorVer->AdjustedDispPosY,
		         rtfbb, rbfbb);
	}

	if (*tfbb < 0x01000000U && *bfbb < 0x01000000U && *rtfbb < 0x01000000U && *rbfbb < 0x01000000U) {
		shifted = 0;
	} else {
		shifted = 1;
	}

	if (shifted) {
		*tfbb >>= 5;
		*bfbb >>= 5;
		*rtfbb >>= 5;
		*rbfbb >>= 5;
	}

	regs[VI_TOP_FIELD_BASE_LEFT_U] = (u16)*tfbb & 0xFFFF;
	MARK_CHANGED(VI_TOP_FIELD_BASE_LEFT_U);
	regs[VI_TOP_FIELD_BASE_LEFT] = (shifted << 12) | ((*tfbb >> 16) | (HorVer->xof << 8));
	MARK_CHANGED(VI_TOP_FIELD_BASE_LEFT);
	regs[VI_BTTM_FIELD_BASE_LEFT_U] = (u16)*bfbb & 0xFFFF;
	MARK_CHANGED(VI_BTTM_FIELD_BASE_LEFT_U);
	regs[VI_BTTM_FIELD_BASE_LEFT] = (*bfbb >> 16);
	MARK_CHANGED(VI_BTTM_FIELD_BASE_LEFT);

	if (HorVer->threeD) {
		regs[VI_TOP_FIELD_BASE_RIGHT_U] = (u16)*rtfbb & 0xFFFF;
		MARK_CHANGED(VI_TOP_FIELD_BASE_RIGHT_U);
		regs[VI_TOP_FIELD_BASE_RIGHT] = *rtfbb >> 16;
		MARK_CHANGED(VI_TOP_FIELD_BASE_RIGHT);
		regs[VI_BTTM_FIELD_BASE_RIGHT_U] = (u16)*rbfbb & 0xFFFF;
		MARK_CHANGED(VI_BTTM_FIELD_BASE_RIGHT_U);
		regs[VI_BTTM_FIELD_BASE_RIGHT] = *rbfbb >> 16;
		MARK_CHANGED(VI_BTTM_FIELD_BASE_RIGHT);
	}
}

static void setHorizontalRegs(VITiming* tm, u16 dispPosX, u16 dispSizeX)
{
	u32 hbe;
	u32 hbs;
	u32 hbeLo;
	u32 hbeHi;

	regs[VI_HORIZ_TIMING_0U] = (u16)(u32)tm->hlw;
	MARK_CHANGED(VI_HORIZ_TIMING_0U);
	regs[VI_HORIZ_TIMING_0L] = tm->hce | (tm->hcs << 8);
	MARK_CHANGED(VI_HORIZ_TIMING_0L);

	if (HorVer.tv == VI_HD720) {
		hbe = (u32)(tm->hbe640 + 172);
		hbs = tm->hbs640;
	} else {
		hbe = tm->hbe640 - 40 + dispPosX;
		hbs = tm->hbs640 + 40 + dispPosX - (720 - dispSizeX);
	}

	hbeLo                    = hbe & 0x1FF;
	hbeHi                    = hbe >> 9;
	regs[VI_HORIZ_TIMING_1U] = tm->hsy | (hbeLo << 7);
	MARK_CHANGED(VI_HORIZ_TIMING_1U);
	regs[VI_HORIZ_TIMING_1L] = hbeHi | (hbs * 2);
	MARK_CHANGED(VI_HORIZ_TIMING_1L);
}

static void setVerticalRegs(u16 dispPosY, u16 dispSizeY, u8 equ, u16 acv, u16 prbOdd, u16 prbEven, u16 psbOdd, u16 psbEven, BOOL black)
{
	u16 actualPrbOdd;
	u16 actualPrbEven;
	u16 actualPsbOdd;
	u16 actualPsbEven;
	u16 actualAcv;
	u16 c;
	u16 d;

	if (HorVer.nonInter == VI_PROGRESSIVE || HorVer.nonInter == 3) {
		c = 1;
		d = 2;
	} else {
		c = 2;
		d = 1;
	}

	if ((dispPosY % 2) == 0) {
		actualPrbOdd  = prbOdd + (d * dispPosY);
		actualPsbOdd  = psbOdd + (d * (((c * acv) - dispSizeY) - dispPosY));
		actualPrbEven = prbEven + (d * dispPosY);
		actualPsbEven = psbEven + (d * (((c * acv) - dispSizeY) - dispPosY));
	} else {
		actualPrbOdd  = prbEven + (d * dispPosY);
		actualPsbOdd  = psbEven + (d * (((c * acv) - dispSizeY) - dispPosY));
		actualPrbEven = prbOdd + (d * dispPosY);
		actualPsbEven = psbOdd + (d * (((c * acv) - dispSizeY) - dispPosY));
	}

	actualAcv = dispSizeY / c;

	if (black) {
		actualPrbOdd += 2 * actualAcv - 2;
		actualPsbOdd += 2;
		actualPrbEven += 2 * actualAcv - 2;
		actualPsbEven += 2;
		actualAcv = 0;
	}

	regs[VI_VERT_TIMING] = equ | (actualAcv << 4);
	MARK_CHANGED(VI_VERT_TIMING);
	regs[VI_VERT_TIMING_ODD_U] = (u16)(u32)actualPrbOdd;
	MARK_CHANGED(VI_VERT_TIMING_ODD_U);
	regs[VI_VERT_TIMING_ODD] = (u16)(u32)actualPsbOdd;
	MARK_CHANGED(VI_VERT_TIMING_ODD);
	regs[VI_VERT_TIMING_EVEN_U] = (u16)(u32)actualPrbEven;
	MARK_CHANGED(VI_VERT_TIMING_EVEN_U);
	regs[VI_VERT_TIMING_EVEN] = (u16)(u32)actualPsbEven;
	MARK_CHANGED(VI_VERT_TIMING_EVEN);
}

static void PrintDebugPalCaution(void)
{
	static u32 message;

	if (message == 0) {
		message = 1;
		OSReport("***************************************\n");
		OSReport(" ! ! ! C A U T I O N ! ! !             \n");
		OSReport("This TV format \"DEBUG_PAL\" is only for \n");
		OSReport("temporary solution until PAL DAC board \n");
		OSReport("is available. Please do NOT use this   \n");
		OSReport("mode in real games!!!                  \n");
		OSReport("***************************************\n");
	}
}

void VIConfigure(const GXRenderModeObj* rm)
{
	VITiming* tm;
	u32 regDispCfg;
	u32 regClksel;
	BOOL enabled;
	u32 newNonInter;
	u32 tvInBootrom;
	u32 tvInGame;

	enabled     = OSDisableInterrupts();
	newNonInter = rm->viTVmode & 3;

	if (HorVer.nonInter != newNonInter) {
		changeMode      = 1;
		HorVer.nonInter = newNonInter;
	}

	tvInGame    = (u32)rm->viTVmode >> 2;
	tvInBootrom = *(u32*)OSPhysicalToCached(0xCC);

	if (tvInGame == VI_DEBUG_PAL) {
		PrintDebugPalCaution();
	}

	if (((tvInBootrom != VI_PAL && tvInBootrom != VI_EURGB60) && (tvInGame == VI_PAL || tvInGame == VI_EURGB60))
	    || ((tvInBootrom == VI_PAL || tvInBootrom == VI_EURGB60) && (tvInGame != VI_PAL && tvInGame != VI_EURGB60))) {
		OSPanic(__FILE__, 2651, "VIConfigure(): Tried to change mode from (%d) to (%d), which is forbidden\n", tvInBootrom, tvInGame);
	}

	if ((tvInGame == VI_NTSC) || (tvInGame == VI_MPAL)) {
		HorVer.tv = tvInBootrom;
	} else {
		HorVer.tv = tvInGame;
	}

	HorVer.DispPosX  = rm->viXOrigin;
	HorVer.DispPosY  = (HorVer.nonInter == VI_NON_INTERLACE) ? (u16)(rm->viYOrigin * 2) : rm->viYOrigin;
	HorVer.DispSizeX = rm->viWidth;
	HorVer.FBSizeX   = rm->fbWidth;
	HorVer.FBSizeY   = rm->xfbHeight;
	HorVer.FBMode    = rm->xFBmode;
	HorVer.PanSizeX  = HorVer.FBSizeX;
	HorVer.PanSizeY  = HorVer.FBSizeY;
	HorVer.PanPosX   = 0;
	HorVer.PanPosY   = 0;
	HorVer.DispSizeY = (HorVer.nonInter == VI_PROGRESSIVE) ? HorVer.PanSizeY
	                 : (HorVer.nonInter == 3)              ? HorVer.PanSizeY
	                 : (HorVer.FBMode == VI_XFBMODE_SF)    ? (u16)(HorVer.PanSizeY * 2)
	                                                       : HorVer.PanSizeY;
	HorVer.threeD    = (HorVer.nonInter == 3) ? TRUE : FALSE;

	tm            = getTiming((HorVer.tv << 2) + HorVer.nonInter);
	HorVer.timing = tm;

	AdjustPosition(tm->acv);
	setInterruptRegs(tm);

	regDispCfg = regs[VI_DISP_CONFIG];
	regClksel  = regs[VI_CLOCK_SEL];

	if (HorVer.nonInter == VI_PROGRESSIVE || HorVer.nonInter == 3) {
		regDispCfg = (((u32)(regDispCfg)) & ~0x00000004) | (((u32)(1)) << 2);

		if (HorVer.tv == VI_HD720) {
			regClksel = (((u32)(regClksel)) & ~0x00000001);
		} else {
			regClksel = (((u32)(regClksel)) & ~0x00000001) | (((u32)(1)) << 0);
		}
	} else {
		SET_VI_DISP_FIELD(2722, regDispCfg, 1, 2, HorVer.nonInter & 1);
		regClksel = (((u32)(regClksel)) & ~0x00000001);
	}

	SET_VI_DISP_FIELD(2726, regDispCfg, 1, 3, HorVer.threeD);

	if ((HorVer.tv == VI_PAL) || (HorVer.tv == VI_MPAL) || (HorVer.tv == 3)) {
		SET_VI_DISP_FIELD(2730, regDispCfg, 2, 8, HorVer.tv);
	} else {
		regDispCfg = (((u32)(regDispCfg)) & ~0x00000300);
	}

	regs[VI_DISP_CONFIG] = regDispCfg;
	regs[VI_CLOCK_SEL]   = (u16)regClksel;

	MARK_CHANGED(VI_DISP_CONFIG);
	MARK_CHANGED(VI_CLOCK_SEL);

	setScalingRegs(HorVer.PanSizeX, HorVer.DispSizeX, HorVer.threeD);
	setHorizontalRegs(tm, HorVer.AdjustedDispPosX, HorVer.DispSizeX);
	setBBIntervalRegs(tm);
	setPicConfig(HorVer.FBSizeX, HorVer.FBMode, HorVer.PanPosX, HorVer.PanSizeX, &HorVer.wordPerLine, &HorVer.std, &HorVer.wpl,
	             &HorVer.xof);
	if (FBSet != 0) {
		setFbbRegs(&HorVer, &HorVer.tfbb, &HorVer.bfbb, &HorVer.rtfbb, &HorVer.rbfbb);
	}
	setVerticalRegs(HorVer.AdjustedDispPosY, HorVer.AdjustedDispSizeY, tm->equ, tm->acv, tm->prbOdd, tm->prbEven, tm->psbOdd, tm->psbEven,
	                HorVer.black);
	OSRestoreInterrupts(enabled);
}

void VIConfigurePan(u16 xOrg, u16 yOrg, u16 width, u16 height)
{
	BOOL enabled;
	VITiming* tm;

	enabled          = OSDisableInterrupts();
	HorVer.PanPosX   = xOrg;
	HorVer.PanPosY   = yOrg;
	HorVer.PanSizeX  = width;
	HorVer.PanSizeY  = height;
	HorVer.DispSizeY = (HorVer.nonInter == VI_PROGRESSIVE) ? HorVer.PanSizeY
	                 : (HorVer.nonInter == 3)              ? HorVer.PanSizeY
	                 : (HorVer.FBMode == VI_XFBMODE_SF)    ? (u16)(HorVer.PanSizeY * 2)
	                                                       : HorVer.PanSizeY;
	tm               = HorVer.timing;
	AdjustPosition(tm->acv);
	setScalingRegs(HorVer.PanSizeX, HorVer.DispSizeX, HorVer.threeD);
	setPicConfig(HorVer.FBSizeX, HorVer.FBMode, HorVer.PanPosX, HorVer.PanSizeX, &HorVer.wordPerLine, &HorVer.std, &HorVer.wpl,
	             &HorVer.xof);
	if (FBSet != 0) {
		setFbbRegs(&HorVer, &HorVer.tfbb, &HorVer.bfbb, &HorVer.rtfbb, &HorVer.rbfbb);
	}
	setVerticalRegs(HorVer.AdjustedDispPosY, HorVer.DispSizeY, tm->equ, tm->acv, tm->prbOdd, tm->prbEven, tm->psbOdd, tm->psbEven,
	                HorVer.black);
	OSRestoreInterrupts(enabled);
}

void VIFlush(void)
{
	BOOL enabled;
	s32 regIndex;

	enabled = OSDisableInterrupts();
	shdwChangeMode |= changeMode;
	changeMode = 0;
	shdwChanged |= changed;

	while (changed != 0) {
		regIndex           = cntlzd(changed);
		shdwRegs[regIndex] = regs[regIndex];
		changed &= ~VI_REG_BIT(regIndex);
	}

	flushFlag     = 1;
	flushFlag3in1 = 1;
	NextBufAddr   = HorVer.bufAddr;
	OSRestoreInterrupts(enabled);
}

void VISetNextFrameBuffer(void* fb)
{
	BOOL enabled;

	enabled        = OSDisableInterrupts();
	HorVer.bufAddr = (u32)fb;
	FBSet          = 1;
	setFbbRegs(&HorVer, &HorVer.tfbb, &HorVer.bfbb, &HorVer.rtfbb, &HorVer.rbfbb);
	OSRestoreInterrupts(enabled);
}

void VISetBlack(BOOL black)
{
	BOOL enabled;
	VITiming* tm;

	enabled      = OSDisableInterrupts();
	HorVer.black = black;
	tm           = HorVer.timing;
	setVerticalRegs(HorVer.AdjustedDispPosY, HorVer.DispSizeY, tm->equ, tm->acv, tm->prbOdd, tm->prbEven, tm->psbOdd, tm->psbEven,
	                HorVer.black);
	OSRestoreInterrupts(enabled);
}

u32 VIGetRetraceCount(void)
{
	return retraceCount;
}

static void GetCurrentDisplayPosition(u32* hct, u32* vct)
{
	u32 hcount, vcount0, vcount;
	vcount = __VIRegs[VI_VERT_COUNT] & VI_POSITION_MASK;

	do {
		vcount0 = vcount;
		hcount  = __VIRegs[VI_HORIZ_COUNT] & VI_POSITION_MASK;
		vcount  = __VIRegs[VI_VERT_COUNT] & VI_POSITION_MASK;
	} while (vcount0 != vcount);

	*hct = hcount;
	*vct = vcount;
}

static u32 getCurrentHalfLine(void)
{
	u32 hcount, vcount;
	GetCurrentDisplayPosition(&hcount, &vcount);

	return ((vcount - 1) << 1) + ((hcount - 1) / CurrTiming->hlw);
}

static u32 getCurrentFieldEvenOdd(void)
{
	return (getCurrentHalfLine() < CurrTiming->nhlines) ? 1 : 0;
}

u32 VIGetCurrentLine(void)
{
	u32 halfLine;
	VITiming* tm;
	BOOL enabled;

	tm       = CurrTiming;
	enabled  = OSDisableInterrupts();
	halfLine = getCurrentHalfLine();
	OSRestoreInterrupts(enabled);
	if (halfLine >= tm->nhlines) {
		halfLine -= tm->nhlines;
	}
	return halfLine >> 1U;
}

u32 VIGetTvFormat(void)
{
	u32 format;
	BOOL enabled;

	enabled = OSDisableInterrupts();

	switch (CurrTvMode) {
	case VI_NTSC:
	case VI_DEBUG:
	case 6:
	case 7:
	case 8:
		format = VI_NTSC;
		break;
	case VI_PAL:
	case VI_DEBUG_PAL:
		format = VI_PAL;
		break;
	case VI_EURGB60:
	case VI_MPAL:
		format = CurrTvMode;
		break;
	}

	OSRestoreInterrupts(enabled);
	return format;
}

u32 VIGetScanMode(void)
{
	u32 scanMode;
	BOOL enabled = OSDisableInterrupts();

	if ((u32)(__VIRegs[VI_CLOCK_SEL] & 1) == 1) {
		scanMode = VI_PROGRESSIVE;
	} else if (!((__VIRegs[VI_DISP_CONFIG] & VI_DISP_NON_INTERLACE) >> 2)) {
		scanMode = VI_INTERLACE;
	} else {
		scanMode = VI_NON_INTERLACE;
	}

	OSRestoreInterrupts(enabled);
	return scanMode;
}

u32 VIGetDTVStatus(void)
{
	u32 dtvStatus;
	BOOL enabled = OSDisableInterrupts();

	dtvStatus = __VIRegs[VI_DTV_STAT] & 3;
	OSRestoreInterrupts(enabled);
	return dtvStatus & 1;
}

void __VIDisplayPositionToXY(u32 hct, u32 vct, s16* x, s16* y)
{
	u32 halfLine = ((vct - 1) << 1) + ((hct - 1) / CurrTiming->hlw);

	if (HorVer.nonInter == VI_INTERLACE) {
		if (halfLine < CurrTiming->nhlines) {
			if (halfLine < CurrTiming->equ * 3 + CurrTiming->prbOdd) {
				*y = -1;
			} else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbOdd) {
				*y = -1;
			} else {
				*y = (s16)((halfLine - CurrTiming->equ * 3 - CurrTiming->prbOdd) & ~1);
			}
		} else {
			halfLine -= CurrTiming->nhlines;

			if (halfLine < CurrTiming->equ * 3 + CurrTiming->prbEven) {
				*y = -1;
			} else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbEven) {
				*y = -1;
			} else {
				*y = (s16)(((halfLine - CurrTiming->equ * 3 - CurrTiming->prbEven) & ~1) + 1);
			}
		}
	} else if (HorVer.nonInter == VI_NON_INTERLACE) {
		if (halfLine >= CurrTiming->nhlines) {
			halfLine -= CurrTiming->nhlines;
		}

		if (halfLine < CurrTiming->equ * 3 + CurrTiming->prbOdd) {
			*y = -1;
		} else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbOdd) {
			*y = -1;
		} else {
			*y = (s16)((halfLine - CurrTiming->equ * 3 - CurrTiming->prbOdd) & ~1);
		}
	} else if (HorVer.nonInter == VI_PROGRESSIVE) {
		if (halfLine < CurrTiming->nhlines) {
			if (halfLine < CurrTiming->equ * 3 + CurrTiming->prbOdd) {
				*y = -1;
			} else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbOdd) {
				*y = -1;
			} else {
				*y = (s16)(halfLine - CurrTiming->equ * 3 - CurrTiming->prbOdd);
			}
		} else {
			halfLine -= CurrTiming->nhlines;

			if (halfLine < CurrTiming->equ * 3 + CurrTiming->prbEven) {
				*y = -1;
			} else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbEven) {
				*y = -1;
			} else
				*y = (s16)((halfLine - CurrTiming->equ * 3 - CurrTiming->prbEven) & ~1);
		}
	}

	*x = (s16)(hct - 1);
}

void __VIGetCurrentPosition(s16* x, s16* y)
{
	u32 hcount, vcount;
	GetCurrentDisplayPosition(&hcount, &vcount);
	__VIDisplayPositionToXY(hcount, vcount, x, y);
}

BOOL __VIResetDev0Idle()
{
	__VIDimmingFlag_DEV_IDLE[0] = 0;
	return TRUE;
}

BOOL VIEnableDVDStopMotor(BOOL enable)
{
	BOOL old               = __VIDVDStopFlag_Enable;
	__VIDVDStopFlag_Enable = enable;
	return old;
}

BOOL VIEnableDimming(BOOL enable)
{
	u8 value;
	BOOL old = __VIDimmingFlag_Enable;

	if (enable == TRUE) {
		value = SCGetScreenSaverMode();

		if (value == 0) {
			enable = FALSE;
		}
	}

	__VIDimmingFlag_Enable = enable;
	return old;
}

VITimeToDIM VISetTimeToDimming(VITimeToDIM time)
{
	VITimeToDIM old_time  = g_current_time_to_dim;
	g_current_time_to_dim = time;

	switch (VIGetTvFormat()) {
	case VI_PAL:
		switch (g_current_time_to_dim) {
		case VI_DM_10M:
			NEW_TIME_TO_DIMMING = 30000;
			break;
		case VI_DM_15M:
			NEW_TIME_TO_DIMMING = 45000;
			break;
		default:
			NEW_TIME_TO_DIMMING = 15000;
			break;
		}
		break;
	default:
		switch (g_current_time_to_dim) {
		case VI_DM_10M:
			NEW_TIME_TO_DIMMING = 36000;
			break;
		case VI_DM_15M:
			NEW_TIME_TO_DIMMING = 54000;
			break;
		default:
			NEW_TIME_TO_DIMMING = 18000;
			break;
		}
		break;
	}
	return old_time;
}

BOOL VIResetDimmingCount()
{
	return __VIResetDev0Idle();
}

BOOL __VIResetRFIdle()
{
	__VIDimmingFlag_RF_IDLE = 0;
	return TRUE;
}

BOOL __VIResetSIIdle()
{
	__VIDimmingFlag_SI_IDLE = 0;
	return TRUE;
}
