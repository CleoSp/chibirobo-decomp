#ifndef REVOLUTION_IPC_H
#define REVOLUTION_IPC_H
// IOS inter-processor calls: SMGCommunity/Petari's (CC0) libs/RVL_SDK/include/revolution/ipc.h,
// ipc/*.h, private/ipc.h and private/ios*.h in one header.
#include "types.h"

BEGIN_SCOPE_EXTERN_C

typedef s32 IOSError;
typedef s32 IOSFd;
typedef s32 IOSHeapId;
typedef u32 IOSUid;
typedef u16 IOSGid;
typedef u32 IOSResourceHandle;

#define IOS_ERROR_OK              0
#define IOS_ERROR_ACCESS          -1
#define IOS_ERROR_EXISTS          -2
#define IOS_ERROR_INTR            -3
#define IOS_ERROR_INVALID         -4
#define IOS_ERROR_MAX             -5
#define IOS_ERROR_NOEXISTS        -6
#define IOS_ERROR_QEMPTY          -7
#define IOS_ERROR_QFULL           -8
#define IOS_ERROR_UNKNOWN         -9
#define IOS_ERROR_NOTREADY        -10
#define IOS_ERROR_ECC             -11
#define IOS_ERROR_ECC_CRIT        -12
#define IOS_ERROR_BADBLOCK        -13
#define IOS_ERROR_INVALID_OBJTYPE -14
#define IOS_ERROR_INVALID_RNG     -15
#define IOS_ERROR_INVALID_FLAG    -16
#define IOS_ERROR_INVALID_FORMAT  -17
#define IOS_ERROR_INVALID_VERSION -18
#define IOS_ERROR_INVALID_SIGNER  -19
#define IOS_ERROR_FAIL_CHECKVALUE -20
#define IOS_ERROR_FAIL_INTERNAL   -21
#define IOS_ERROR_FAIL_ALLOC      -22
#define IOS_ERROR_INVALID_SIZE    -23

// the IOS results dvd_broadway.c tells apart
enum {
	IPC_RESULT_ACCESS   = IOS_ERROR_ACCESS,
	IPC_RESULT_CONN_MAX = IOS_ERROR_MAX,
	IPC_RESULT_NOENT    = IOS_ERROR_NOEXISTS,
};

// whence values of IOS_Seek
enum {
	IPC_SEEK_BEG,
	IPC_SEEK_CUR,
	IPC_SEEK_END,
};

typedef IOSError (*IOSIpcCb)(IOSError result, void* arg);

typedef struct IOSIoVector {
	void* base;
	u32 length;
} IOSIoVector;

// request arguments, one per command
typedef struct {
	u8* path;
	u32 flags;
	IOSUid uid;
	IOSGid gid;
} IOSResourceOpen;

typedef struct {
	u8* outPtr;
	u32 outLen;
} IOSResourceRead;

typedef struct {
	u8* inPtr;
	u32 inLen;
} IOSResourceWrite;

typedef struct {
	s32 offset;
	u32 whence;
} IOSResourceSeek;

typedef struct {
	u32 cmd;
	u8* inPtr;
	u32 inLen;
	u8* outPtr;
	u32 outLen;
} IOSResourceIoctl;

typedef struct {
	u32 cmd;
	u32 readCount;
	u32 writeCount;
	IOSIoVector* vector;
} IOSResourceIoctlv;

typedef struct {
	u32 cmd;
	s32 status;
	IOSResourceHandle handle;
	union {
		IOSResourceOpen open;
		IOSResourceRead read;
		IOSResourceWrite write;
		IOSResourceSeek seek;
		IOSResourceIoctl ioctl;
		IOSResourceIoctlv ioctlv;
	} args;
} IOSResourceRequest;

/* ipcMain.c */
void IPCInit(void);
extern void IPCReInit(void);
extern u32 IPCReadReg(u32);
extern void IPCWriteReg(u32, u32);
extern void* IPCGetBufferHi(void);
extern void* IPCGetBufferLo(void);
extern void IPCSetBufferLo(void*);

/* ipcclt.c */
IOSError IPCCltInit(void);
extern IOSError IPCCltReInit(void);
s32 IOS_OpenAsync(const char*, u32, IOSIpcCb, void*);
s32 IOS_Open(const char*, u32);
s32 IOS_CloseAsync(IOSFd, IOSIpcCb, void*);
s32 IOS_Close(s32);
s32 IOS_ReadAsync(IOSFd, void*, u32, IOSIpcCb, void*);
s32 IOS_Read(IOSFd, void*, u32);
s32 IOS_WriteAsync(IOSFd, void*, u32, IOSIpcCb, void*);
s32 IOS_Write(IOSFd, void*, u32);
s32 IOS_SeekAsync(IOSFd, s32, u32, IOSIpcCb, void*);
s32 IOS_Seek(IOSFd, s32, u32);
s32 IOS_IoctlAsync(s32, s32, void*, u32, void*, u32, IOSIpcCb, void*);
s32 IOS_Ioctl(IOSFd, s32, void*, u32, void*, u32);
IOSError IOS_IoctlvAsync(IOSFd, s32, u32, u32, IOSIoVector*, IOSIpcCb, void*);
IOSError IOS_Ioctlv(IOSFd, s32, u32, u32, IOSIoVector*);
s32 IOS_IoctlvReboot(s32, s32, u32, u32, IOSIoVector*);

/* memory.c */
IOSHeapId iosCreateHeap(void*, u32);
void* iosAllocAligned(IOSHeapId, u32, u32);
IOSError iosFree(IOSHeapId, void*);

/* ipcProfile.c */
void IPCiProfInit(void);
void IPCiProfQueueReq(void*, s32);
void IPCiProfAck(void);
void IPCiProfReply(void*, s32);

END_SCOPE_EXTERN_C

#endif
