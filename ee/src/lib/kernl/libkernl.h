/*
 * freesce libkernl -- internal declarations shared by the per-function
 * members.  One object per function keeps the archive pull-granularity
 * fine enough that a link mixing freesce and another kernel library
 * (e.g. SCE's libkernl.a) never pulls two definitions of the same
 * function.
 *
 * crt0 contract (observed boot ABI; not in SCE's public headers):
 *   InitMainThread(gp, stack, stack_size, args, root) -> sp
 *   InitHeap(end, heap_size)
 * _freesce_EnableInt is freesce's own hook: `ei` on hardware, a no-op
 * on SKY (see the member source).
 */
#ifndef _FREESCE_LIBKERNL_H_
#define _FREESCE_LIBKERNL_H_

#include <stdint.h>
/* Pull in eekernel.h so every kernl source compiles against the same
 * prototypes the SDK headers advertise: mismatches (wrong arg counts
 * on kernel entries) then fail the build instead of the link. */
#include <eekernel.h>

int InitMainThread(unsigned gp, void *stack, int stack_size,
		   void *args, void *root);
int InitHeap(void *end, int size);
void _InitSys(void);
void _freesce_EnableInt(void);
void InitAlarm(void);
void InitExecPS2(void);

/*
 * Syscall wrappers.
 *
 * The EE kernel takes its call number in $3 and the arguments in $4..$7 --
 * the ordinary o32 argument registers -- and returns in $2.  A negative
 * number selects the interrupt-context flavour of the same call, which is
 * why the i-prefixed entries below pass one: SCE's own klib.o does
 * `li $v1,-26; syscall' for _iEnableIntc against `li $v1,20' for
 * _EnableIntc.  Read off SCE's libkernl.a, not guessed.
 *
 * Register asm variables rather than a hand-written `move' sequence, so
 * the compiler can place the arguments itself and the return value comes
 * back without a second move.  Verified by disassembling the result
 * against SCE's.
 */

static __inline__ int
_fs_sc0(int num)
{
	register int n  __asm__("$3") = num;
	register int rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv) : "r"(n)
			 : "$4", "$5", "$6", "$7", "memory");
	return rv;
}

static __inline__ int
_fs_sc1(int num, int a)
{
	register int n  __asm__("$3") = num;
	register int r4 __asm__("$4") = a;
	register int rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv) : "r"(n), "r"(r4)
			 : "$5", "$6", "$7", "memory");
	return rv;
}

static __inline__ int
_fs_sc2(int num, int a, int b)
{
	register int n  __asm__("$3") = num;
	register int r4 __asm__("$4") = a;
	register int r5 __asm__("$5") = b;
	register int rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv) : "r"(n), "r"(r4), "r"(r5)
			 : "$6", "$7", "memory");
	return rv;
}

static __inline__ int
_fs_sc3(int num, int a, int b, int c)
{
	register int n  __asm__("$3") = num;
	register int r4 __asm__("$4") = a;
	register int r5 __asm__("$5") = b;
	register int r6 __asm__("$6") = c;
	register int rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv)
			 : "r"(n), "r"(r4), "r"(r5), "r"(r6)
			 : "$7", "memory");
	return rv;
}

static __inline__ int
_fs_sc4(int num, int a, int b, int c, int d)
{
	register int n  __asm__("$3") = num;
	register int r4 __asm__("$4") = a;
	register int r5 __asm__("$5") = b;
	register int r6 __asm__("$6") = c;
	register int r7 __asm__("$7") = d;
	register int rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv)
			 : "r"(n), "r"(r4), "r"(r5), "r"(r6), "r"(r7)
			 : "memory");
	return rv;
}

/* 5-arg flavour: the EABI this SDK targets (e_flags "eabi64") passes
 * up to 8 integer args in registers, $8.. picking up where the o32-
 * shaped $4-$7 leave off -- confirmed from tlbfunc.o's kSetTLBEntry/
 * kGetTLBEntry, whose 5th C parameter arrives in $8. */
static __inline__ int
_fs_sc5(int num, int a, int b, int c, int d, int e)
{
	register int n  __asm__("$3") = num;
	register int r4 __asm__("$4") = a;
	register int r5 __asm__("$5") = b;
	register int r6 __asm__("$6") = c;
	register int r7 __asm__("$7") = d;
	register int r8 __asm__("$8") = e;
	register int rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv)
			 : "r"(n), "r"(r4), "r"(r5), "r"(r6), "r"(r7), "r"(r8)
			 : "memory");
	return rv;
}

/* 64-bit flavours: the EE's registers are 64 bits wide, so a uint64_t is
 * one register like everything else. */
static __inline__ uint64_t
_fs_sc0_64(int num)
{
	register int      n  __asm__("$3") = num;
	register uint64_t rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv) : "r"(n)
			 : "$4", "$5", "$6", "$7", "memory");
	return rv;
}

static __inline__ uint64_t
_fs_sc1_64(int num, uint64_t a)
{
	register int      n  __asm__("$3") = num;
	register uint64_t r4 __asm__("$4") = a;
	register uint64_t rv __asm__("$2");
	__asm__ volatile("syscall" : "=r"(rv) : "r"(n), "r"(r4)
			 : "$5", "$6", "$7", "memory");
	return rv;
}

/* Status.EIE, bit 16 -- the bit DIntr/EIntr report and restore. */
#define _FS_STATUS_EIE	0x00010000

static __inline__ int
_fs_eie(void)
{
	int status;
	__asm__ volatile("mfc0 %0, $12" : "=r"(status));
	return status & _FS_STATUS_EIE;
}

/* INTC_STAT: write-1-to-clear.  Bit 2 is VBLANK_START, which is what
 * VSync waits on. */
#define _FS_INTC_STAT	((volatile uint32_t *)0x1000f000)
#define _FS_INTC_VB_ON	0x00000004

/* raw kernel entries, called by the wrappers that bracket them with
 * DIntr/EIntr.  _SetAlarm/_ReleaseAlarm/_iSetAlarm/_iReleaseAlarm are
 * NOT here any more as of 2.4: their DIntr/EIntr-bracketed wrapper in
 * intr.c is gone at 2.4 (confirmed absent from the real intr.o), so
 * SetAlarm/ReleaseAlarm/iSetAlarm/iReleaseAlarm are plain raw slots
 * living directly in klib.o now, renumbered -- see klib.c. */
int _EnableIntc(int intc);
int _DisableIntc(int intc);
int _EnableDmac(int dmac);
int _DisableDmac(int dmac);
int _iEnableIntc(int intc);
int _iDisableIntc(int intc);
int _iEnableDmac(int dmac);
int _iDisableDmac(int dmac);
int _iWakeupThread(int tid);
int _iRotateThreadReadyQueue(int prio);
int _iSuspendThread(int tid);

/* new at 2.4, no 1.0/2.0 counterpart -- see klib.c's header comment.
 * Returns int like every raw slot: InitTLB (tlbfunc.c) passes its
 * result through, which is also what keeps that call a plain jal. */
int _InitTLB(void);

/* Top of the heap the kernel gave us; sbrk() may not pass it. */
void *EndOfHeap(void);

/* Kernel entries libgraph relies on that neither the SDK's eekernel.h nor
 * freesce's declares -- see the note at the top of include/eekernel.h.
 * Signatures follow libgraph/libgraph_i.h, which is where they are used. */
int      VSync(void);
int64_t  VSync2(void);
int      SetGsCrt(short inter, short omode, short ffmode);
uint64_t GsPutIMR(uint64_t imr);
uint64_t GsGetIMR(void);
uint64_t iGsPutIMR(uint64_t imr);
uint64_t iGsGetIMR(void);
int      SetVSyncFlag(int *flag0, int *flag1);

#endif /* _FREESCE_LIBKERNL_H_ */
