/*
 * eekernel.h -- entry points into the EE kernel.
 *
 * freesce replacement for the SDK header of the same name.  These are not
 * library functions: they are syscalls into the kernel that lives in the low
 * part of memory, and the linker resolves them out of libkernl.a.
 *
 * Almost every call comes in two flavours.  The plain one is for thread
 * context; the i-prefixed one is the version to call from inside an
 * interrupt handler, where the kernel must not reschedule.  Calling the
 * wrong one is not diagnosed anywhere -- it just misbehaves.
 *
 * Note that a few kernel entries libgraph relies on -- VSync, VSync2,
 * SetGsCrt, GsPutIMR/GsGetIMR -- are absent from the SDK's own eekernel.h
 * too, so they are declared where they are used rather than invented here.
 */

#ifndef _EEKERNEL_H_
#define _EEKERNEL_H_

#include <eetypes.h>

#include <stdarg.h>	/* va_list, for sceVprintf  */
#include <stddef.h>	/* size_t, for sceSnprintf  */

/*
 * GetGp and friends are inline asm with no out-of-line copy anywhere, so
 * they need gnu89 inline semantics.  Under C99 rules the same spelling emits
 * an external definition in every translation unit that includes this
 * header, and the duplicates collide at link time.
 */
#ifndef SCE_KERNEL_INLINE
#if defined(__GNUC__) && __GNUC__ >= 4
#define SCE_KERNEL_INLINE  extern __inline__ __attribute__((gnu_inline))
#else
#define SCE_KERNEL_INLINE  extern __inline__
#endif
#endif

/* ------------------------------------------------------------------ *
 *  Limits								      *
 * ------------------------------------------------------------------ */

#define THREAD_ERROR		(-1)
#define MAX_THREADS		256
#define MAX_SEMAPHORES		256
#define MAX_PRIORITY		128
#define MAX_HANDLERS		128
#define MAX_ALARMS		64

/* ------------------------------------------------------------------ *
 *  Interrupt enable / disable					      *
 * ------------------------------------------------------------------ */

#ifdef __cplusplus
extern "C" {
#endif

/*
 * DIntr returns whether interrupts were enabled before the call, so the
 * usual shape is to only re-enable if they were -- that is what sceDmaPause
 * does.
 */
int EIntr(void);
int DIntr(void);

#ifdef __cplusplus
}
#endif

/*
 * DI/EI go through the kernel.  The SDK also carries inline-asm versions
 * guarded by #ifndef EI, but since it defines EI two lines earlier those are
 * unreachable, so the syscall is what SDK-era code actually gets and what we
 * provide.  (The asm form would be `di` plus a spin until COP0 Status bit 16
 * clears; worth knowing if you ever want to bypass the kernel.)
 */
#define EI	EIntr
#define DI	DIntr

/* leaving an interrupt handler: drain, then re-enable */
#define ExitHandler()		__asm__ __volatile__("sync.l; ei")

/* ------------------------------------------------------------------ *
 *  Constants							      *
 * ------------------------------------------------------------------ */

/* argument to FlushCache */
#define WRITEBACK_DCACHE	0
#define INVALIDATE_DCACHE	1
#define INVALIDATE_ICACHE	2
#define INVALIDATE_CACHE	3

/* INTC sources, for EnableIntc and AddIntcHandler */
#define INTC_GS			0
#define INTC_SBUS		1
#define INTC_VBON		2	/* old name for INTC_VBLANK_S */
#define INTC_VBLANK_S		2
#define INTC_VBOF		3	/* old name for INTC_VBLANK_E */
#define INTC_VBLANK_E		3
#define INTC_VIF0		4
#define INTC_VIF1		5
#define INTC_VU0		6
#define INTC_VU1		7
#define INTC_IPU		8
#define INTC_TIM0		9
#define INTC_TIM1		10

/*
 * DMAC channels, for EnableDmac and AddDmacHandler.  Same numbering as the
 * SCE_DMA_* channel ids in eestruct.h; the SIF channels have no names here
 * because the kernel does not hand those out.
 */
#define DMAC_VIF0		0
#define DMAC_VIF1		1
#define DMAC_GIF		2
#define DMAC_FROM_IPU		3
#define DMAC_TO_IPU		4
#define DMAC_FROM_SPR		8
#define DMAC_TO_SPR		9

/* the three non-channel DMAC interrupt sources */
#define DMAC_CIS		13	/* channel interrupt */
#define DMAC_MEIS		14	/* memory FIFO empty */
#define DMAC_BEIS		15	/* bus error */

/* thread status, as reported in ThreadParam.status */
#define THS_RUN			0x01
#define THS_READY		0x02
#define THS_WAIT		0x04
#define THS_SUSPEND		0x08
#define THS_WAITSUSPEND		0x0c
#define THS_DORMANT		0x10

/* units the kernel can reset */
#define INIT_DMAC		0x01
#define INIT_VU1		0x02
#define INIT_VIF1		0x04
#define INIT_GIF		0x08
#define INIT_VU0		0x10
#define INIT_VIF0		0x20
#define INIT_IPU		0x40

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ *
 *  Parameter blocks						      *
 * ------------------------------------------------------------------ */

struct ThreadParam {
	int      status;
	void     (*entry)(void *);
	void     *stack;
	int      stackSize;
	void     *gpReg;
	int      initPriority;
	int      currentPriority;
	uint32_t attr;
	uint32_t option;
	int      waitType;
	int      waitId;
	int      wakeupCount;
};

struct SemaParam {
	int      currentCount;
	int      maxCount;
	int      initCount;
	int      numWaitThreads;
	uint32_t attr;
	uint32_t option;
};

/* ------------------------------------------------------------------ *
 *  The global pointer						      *
 * ------------------------------------------------------------------ */

/*
 * An ERX module is linked with its own $gp, so a module entry point has to
 * install it on the way in and put the caller's back on the way out.  That
 * is what the *_entry.s stubs do.
 */
extern void *_gp;

SCE_KERNEL_INLINE void *GetGp(void);
SCE_KERNEL_INLINE void *GetGp(void)
{
	void *gp;
	__asm__ __volatile__ (
		"move	%0, $28\n"
		: "=r"(gp)
		:
		: "memory"
	);
	return gp;
}

SCE_KERNEL_INLINE void *SetGp(void *newgp);
SCE_KERNEL_INLINE void *SetGp(void *newgp)
{
	void *oldgp;
	__asm__ __volatile__ (
		"move	%0, $28\n"
		"move	$28, %1\n"
		: "=&r"(oldgp)
		: "r"(newgp)
		: "memory"
	);
	return oldgp;
}

SCE_KERNEL_INLINE void *SetModuleGp(void);
SCE_KERNEL_INLINE void *SetModuleGp(void)
{
	void *oldgp;
	__asm__ __volatile__ (
		"move	%0, $28\n"
		"move	$28, %1\n"
		: "=&r"(oldgp)
		: "r"(&_gp)
		: "memory"
	);
	return oldgp;
}

/* ------------------------------------------------------------------ *
 *  COP0 and the caches						      *
 * ------------------------------------------------------------------ */

void FlushCache(int mode);
void iFlushCache(int mode);
void SyncDCache(void *start, void *end);
void iSyncDCache(void *start, void *end);
void InvalidDCache(void *start, void *end);
void iInvalidDCache(void *start, void *end);

uint32_t GetCop0(int reg);
uint32_t iGetCop0(int reg);

/* ------------------------------------------------------------------ *
 *  Threads							      *
 * ------------------------------------------------------------------ */

/* 2.0+: lazily-callable bootstrap for the helper thread iWakeupThread/
 * iRotateThreadReadyQueue defer to (see thread.c) -- not part of
 * crt0's boot sequence, an application-callable entry point. */
int  InitThread(void);
int  CreateThread(struct ThreadParam *param);
int  DeleteThread(int tid);
int  StartThread(int tid, void *arg);
void ExitThread(void);
void ExitDeleteThread(void);
int  TerminateThread(int tid);
int  iTerminateThread(int tid);
int  ChangeThreadPriority(int tid, int prio);
int  iChangeThreadPriority(int tid, int prio);
int  RotateThreadReadyQueue(int prio);
int  iRotateThreadReadyQueue(int prio);
int  ReleaseWaitThread(int tid);
int  iReleaseWaitThread(int tid);
int  GetThreadId(void);
int  ReferThreadStatus(int tid, struct ThreadParam *info);
int  iReferThreadStatus(int tid, struct ThreadParam *info);
int  SleepThread(void);
int  WakeupThread(int tid);
int  iWakeupThread(int tid);
int  CancelWakeupThread(int tid);
int  iCancelWakeupThread(int tid);
int  SuspendThread(int tid);
int  iSuspendThread(int tid);
int  ResumeThread(int tid);
int  iResumeThread(int tid);
int  DelayThread(uint32_t usec);

/* ------------------------------------------------------------------ *
 *  Semaphores							      *
 * ------------------------------------------------------------------ */

int CreateSema(struct SemaParam *param);
int DeleteSema(int sid);
int SignalSema(int sid);
int iSignalSema(int sid);
int WaitSema(int sid);
int PollSema(int sid);
int iPollSema(int sid);
int ReferSemaStatus(int sid, struct SemaParam *info);
int iReferSemaStatus(int sid, struct SemaParam *info);

/* ------------------------------------------------------------------ *
 *  Interrupt handlers						      *
 * ------------------------------------------------------------------ */

/* Raw exception-vector installers klib.c implements (syscalls 13/14)
 * but no SDK header previously declared; tlbfunc.c's SetTLBHandler/
 * SetDebugHandler are their only in-tree callers. */
int SetVTLBRefillHandler(int cause, void (*handler)(void));
int SetVCommonHandler(int cause, void (*handler)(void));

int EnableIntc(int intc);
int iEnableIntc(int intc);
int DisableIntc(int intc);
int iDisableIntc(int intc);
int EnableDmac(int dmac);
int iEnableDmac(int dmac);
int DisableDmac(int dmac);
int iDisableDmac(int dmac);

int AddIntcHandler(int intc, int (*handler)(int), int next);
int AddIntcHandler2(int intc, int (*handler)(int, void *, void *), int next,
		    void *arg);
int RemoveIntcHandler(int intc, int hid);
int AddDmacHandler(int dmac, int (*handler)(int), int next);
int AddDmacHandler2(int dmac, int (*handler)(int, void *, void *), int next,
		    void *arg);
int RemoveDmacHandler(int dmac, int hid);

/* Enable/disable a handler already registered via Add{Intc,Dmac}Handler,
 * without removing it -- NEW at 2.0 (klib.o, syscalls 92-95); cross-
 * checked against ps2sdk's kernel.h for signature (byte-parity does not
 * depend on it, see klib.c). */
void EnableIntcHandler(uint32_t cause);
void iEnableIntcHandler(uint32_t cause);
void DisableIntcHandler(uint32_t cause);
void iDisableIntcHandler(uint32_t cause);
void EnableDmacHandler(uint32_t channel);
void iEnableDmacHandler(uint32_t channel);
void DisableDmacHandler(uint32_t channel);
void iDisableDmacHandler(uint32_t channel);

/* nonzero while running in interrupt context */
int QueryIntrContext(void);

void *SetDebugHandler(int cause,
		      void (*h)(uint32_t, uint32_t, uint32_t, uint32_t,
				uint32_t, uint128_t *));

/* ------------------------------------------------------------------ *
 *  OSD / GS configuration -- NEW at 2.0 (klib.o, syscalls 74-79/110/  *
 *  111/114); cross-checked against ps2sdk's kernel.h for signature   *
 *  (byte-parity does not depend on it, see klib.c)		      *
 * ------------------------------------------------------------------ */

void SetOsdConfigParam(void *addr);
void GetOsdConfigParam(void *addr);
void GetGsHParam(void *addr1, void *addr2, void *addr3);
int  GetGsVParam(void);
void SetGsHParam(void *addr1, void *addr2, void *addr3, void *addr4);
void SetGsVParam(int arg1);
void SetOsdConfigParam2(void *config, int size, int offset);
void GetOsdConfigParam2(void *config, int size, int offset);
void SetPgifHandler(void *handler);

/* ------------------------------------------------------------------ *
 *  TLB entries -- NEW at 2.0 (tlbfunc.o); no 1.0 equivalent	      *
 * ------------------------------------------------------------------ */

int PutTLBEntry(uint32_t pagemask, uint32_t entryhi,
		uint32_t entrylo0, uint32_t entrylo1);
int iPutTLBEntry(uint32_t pagemask, uint32_t entryhi,
		 uint32_t entrylo0, uint32_t entrylo1);
int SetTLBEntry(int index, uint32_t pagemask, uint32_t entryhi,
		uint32_t entrylo0, uint32_t entrylo1);
int iSetTLBEntry(int index, uint32_t pagemask, uint32_t entryhi,
		 uint32_t entrylo0, uint32_t entrylo1);
int GetTLBEntry(int index, uint32_t *pagemask, uint32_t *entryhi,
		uint32_t *entrylo0, uint32_t *entrylo1);
int iGetTLBEntry(int index, uint32_t *pagemask, uint32_t *entryhi,
		 uint32_t *entrylo0, uint32_t *entrylo1);
int ProbeTLBEntry(uint32_t entryhi, uint32_t *pagemask,
		  uint32_t *entrylo0, uint32_t *entrylo1);
int iProbeTLBEntry(uint32_t entryhi, uint32_t *pagemask,
		   uint32_t *entrylo0, uint32_t *entrylo1);

void DumpTLB(void);

void (*SetTLBHandler(void (*handler)(void)))(void);
void InitTLBFunctions(void);

/* ------------------------------------------------------------------ *
 *  Alarms and timers						      *
 * ------------------------------------------------------------------ */

int SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg);
int iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg);
int ReleaseAlarm(int id);
int iReleaseAlarm(int id);

int TimerSetAlarm(uint64_t ulSchedule,
		  uint64_t (*cbHandler)(int, uint64_t, uint64_t, void *),
		  void *arg);
int iTimerSetAlarm(uint64_t ulSchedule,
		   uint64_t (*cbHandler)(int, uint64_t, uint64_t, void *),
		   void *arg);
int TimerReleaseAlarm(int id);
int iTimerReleaseAlarm(int id);

/* bus clock conversions */
uint64_t TimerUSec2BusClock(uint32_t uiSec, uint32_t uiUsec);
void     TimerBusClock2USec(uint64_t ulClock, uint32_t *puiSec,
			    uint32_t *puiUsec);
float    TimerBusClock2Freq(uint64_t ulClock);
uint64_t TimerFreq2BusClock(float fFreq);

int SetTimerAlarm(uint64_t ulClock,
		  uint64_t (*cbHandler)(int, uint64_t, uint64_t, void *,
					void *),
		  void *arg);
int iSetTimerAlarm(uint64_t ulClock,
		   uint64_t (*cbHandler)(int, uint64_t, uint64_t, void *,
					 void *),
		   void *arg);
int ReleaseTimerAlarm(int id);
int iReleaseTimerAlarm(int id);

uint64_t GetTimerSystemTime(void);
uint64_t iGetTimerSystemTime(void);

int      AllocTimerCounter(void);
int      iAllocTimerCounter(void);
int      FreeTimerCounter(int id);
int      iFreeTimerCounter(int id);
int      StartTimerCounter(int id);
int      iStartTimerCounter(int id);
int      StopTimerCounter(int id);
int      iStopTimerCounter(int id);
uint64_t SetTimerCount(int id, uint64_t ulNewCount);
uint64_t GetTimerBaseTime(int id);
uint64_t iGetTimerBaseTime(int id);
uint64_t GetTimerCount(int id);
uint64_t iGetTimerCount(int id);

int SetTimerHandler(int id, uint64_t ulSchedule,
		    uint64_t (*cbHandler)(int, uint64_t, uint64_t, void *,
					  void *),
		    void *arg);
int iSetTimerHandler(int id, uint64_t ulSchedule,
		     uint64_t (*cbHandler)(int, uint64_t, uint64_t, void *,
					   void *),
		     void *arg);

int GetTimerUsedUnusedCounters(int *pnUsed, int *pnUnused);
int iGetTimerUsedUnusedCounters(int *pnUsed, int *pnUnused);

/* ------------------------------------------------------------------ *
 *  Other							      *
 * ------------------------------------------------------------------ */

/* grow the scratchpad beyond its default 16K */
int ExpandScratchPad(uint32_t size);

void LoadExecPS2(const char *path, int argc, char *argv[]);
/* NEW at 2.0 (klib.o syscall 7, renamed from 1.0's Exec; syscall 123,
 * renamed from 1.0's SetHeap) -- signatures/argument order per ps2sdk's
 * kernel.h, cross-checked since neither is byte-parity-relevant. */
int  ExecPS2(void *entry, void *gp, int num_args, char *args[]);
void ExecOSD(int num_args, char *args[]);
void Exit(int n);

/*
 * Console output goes to the host through the debug channel, not to stdout,
 * so it works before any of libc is up.  This is what the libraries use to
 * complain.
 */
void scePrintf(const char *fmt, ...);
void sceVprintf(const char *fmt, va_list ap);
int  sceSnprintf(char *buffer, size_t count, const char *fmt, ...);
int  sceVsnprintf(char *buffer, size_t count, const char *fmt, va_list ap);

#ifdef __cplusplus
}
#endif

#endif /* _EEKERNEL_H_ */
