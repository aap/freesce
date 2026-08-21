/* klib.c -- 1.0's kernel API: 130 raw syscall wrappers in one object,
 * `li $v1,N; syscall; jr $ra' (SCE's own `nop' delay slot) with nothing
 * else -- no argument marshalling beyond what the o32 calling convention
 * already does for free, since a0-a3 pass straight through to the
 * syscall untouched.  See _fs_scN in libkernl.h.
 *
 * This is the ROOT of the lineage: no separate thread.o/intr.o/cache.o/
 * diei.o exist yet (their contents are inline elsewhere, or simply not
 * public API yet -- see tty.o/glue.o's DIntr/EIntr findings), and several
 * SDK-familiar names here are NOT what 1.0 actually calls that syscall
 * slot: slot 60, for instance, exports as "RFU060" ("reserved for
 * future use"), not "InitMainThread" -- read off klib.o's own symbol
 * table, not assumed from a later SDK's naming.
 *
 * This is the shipped implementation for 128 of 1.0's 130 names -- 29
 * formerly separate per-function files (SetHeap, print, Deci2Call,
 * GetThreadId, the sema/AddIntcHandler/GsIMR/sceSif* family, ...) were
 * byte-identical to 1.0 and got absorbed here.  SyncDCache/iSyncDCache
 * are the other 2: 1.0's klib.o has them as plain raw-syscall slots
 * (101/-105) too, but freesce ships cache.c's real 2.0-vintage
 * implementations for those two names instead (see cache.c, and
 * LIBKERNL-PLAN.md's Milestone 1.5 status table) -- this file no
 * longer defines them, in either branch below, to avoid a duplicate
 * symbol.  7 more names in this file (EnableIntc, DisableIntc,
 * EnableDmac, DisableDmac, iFlushCache, iWakeupThread, FlushCache)
 * have a sibling in ../2.4-forward/ with genuinely different,
 * later-SDK behaviour (DIntr()/EIntr()-wrapped, real thread logic, or
 * a renumbered syscall) -- that directory is not built and not in
 * VPATH, so this file's plain 1.0 syscall is what actually ships for
 * those names today.  See issues.txt for the full breakdown and
 * ../2.4-forward/README.md for why those sources are worth keeping
 * around.
 *
 * Signatures: 57 of 130 come straight from eekernel.h, ~13 more from
 * the existing per-function files above.  The rest -- almost entirely
 * RFUnnn placeholder slots nothing calls -- use a generic 4-int
 * fallback; the wrapper's compiled bytes do not depend on the
 * signature (unused parameters already sit in a0-a3 by calling
 * convention, so a shorter or longer declared arg list changes nothing
 * about what gets emitted), only the number matters, which is why this
 * uniform guess costs nothing in byte-parity and can be tightened later
 * once/if a real caller shows up.  See issues.txt for the search that
 * established this.
 *
 * Reconstructed from SCE's 1.0 klib.o (DTL-S12000).
 */
#include "libkernl.h"

/* Present in the reference's .data (37B, unreferenced by any code in
 * the object) and nowhere else in the whole 1.0 library -- kept as
 * found, not understood beyond what it visibly says.  It is one array
 * with an embedded NUL, not one string: readelf shows a single
 * "versionID" symbol, and the bytes are two C strings back to back
 * ("versionID:0.30:k0.6.0" then "PsIIlibkernl100") with no final NUL
 * -- the array is sized to exactly 37 so the second string's own
 * implicit terminator has nowhere to go. */
static char versionID[37] = "versionID:0.30:k0.6.0\0PsIIlibkernl100";

#ifdef FREESCE_SKY_STUBS

/* No kernel on the simulator: every one of these is a stub.  Grouped
 * here instead of interleaved per-function since the sim behaviour is
 * uniform and this is already a 130-function file. */

void
RFU000_FullReset(void)
{
}

void
ResetEE(int mode)
{
	(void)mode;
}

int
SetGsCrt(short inter, short omode, short ffmode)
{
	(void)inter; (void)omode; (void)ffmode;
	return 0;
}

int
RFU003(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

/* SKY monitor halt (break 0xffff0); the code rides in $4.  Spelled as
 * the two 10-bit halves the instruction actually has: ee-gcc 2.9's
 * assembler takes a single 20-bit operand, binutils 15 does not and
 * wants `break code1,code2'. Both encode 0x03fffc0d, so this is the
 * same instruction in a spelling both accept. */
__attribute__((noreturn)) void
Exit(int n)
{
	(void)n;
	__asm__ volatile("break 0x3ff,0x3f0" ::: "memory");
	for(;;)
		;
}

int
RFU005(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
Load(const char *path, int argc, char *argv[])
{
	(void)path; (void)argc; (void)argv;
	return 0;
}

int
Exec(int gp, void *entry, int argc, char *argv[])
{
	(void)gp; (void)entry; (void)argc; (void)argv;
	return 0;
}

int
RFU008(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU009(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
AddSbusIntcHandler(int cause, int (*handler)(int), int next)
{
	(void)cause; (void)handler; (void)next;
	return 0;
}

int
RemoveSbusIntcHandler(int cause, int hid)
{
	(void)cause; (void)hid;
	return 0;
}

int
Interrupt2Iop(int cause)
{
	(void)cause;
	return 0;
}

int
SetVTLBRefillHandler(int cause, void (*handler)(void))
{
	(void)cause; (void)handler;
	return 0;
}

int
SetVCommonHandler(int cause, void (*handler)(void))
{
	(void)cause; (void)handler;
	return 0;
}

int
SetVInterruptHandler(int cause, void (*handler)(void))
{
	(void)cause; (void)handler;
	return 0;
}

int
AddIntcHandler(int intc, int (*handler)(int), int next)
{
	(void)intc; (void)handler; (void)next;
	return 0;
}

int
RemoveIntcHandler(int intc, int hid)
{
	(void)intc; (void)hid;
	return 0;
}

int
AddDmacHandler(int dmac, int (*handler)(int), int next)
{
	(void)dmac; (void)handler; (void)next;
	return 0;
}

int
RemoveDmacHandler(int dmac, int hid)
{
	(void)dmac; (void)hid;
	return 0;
}

int
EnableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
DisableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
EnableDmac(int dmac)
{
	(void)dmac;
	return 0;
}

int
DisableDmac(int dmac)
{
	(void)dmac;
	return 0;
}

int
SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	(void)time; (void)handler; (void)arg;
	return 0;
}

int
ReleaseAlarm(int id)
{
	(void)id;
	return 0;
}

int
iEnableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
iDisableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
iEnableDmac(int dmac)
{
	(void)dmac;
	return 0;
}

int
iDisableDmac(int dmac)
{
	(void)dmac;
	return 0;
}

int
iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	(void)time; (void)handler; (void)arg;
	return 0;
}

int
iReleaseAlarm(int id)
{
	(void)id;
	return 0;
}

int
CreateThread(struct ThreadParam *param)
{
	(void)param;
	return 0;
}

int
DeleteThread(int tid)
{
	(void)tid;
	return 0;
}

int
StartThread(int tid, void *arg)
{
	(void)tid; (void)arg;
	return 0;
}

__attribute__((noreturn)) void
ExitThread(void)
{
	__asm__ volatile("break 0x3ff,0x3f0" ::: "memory");
	for(;;)
		;
}

void
ExitDeleteThread(void)
{
}

int
TerminateThread(int tid)
{
	(void)tid;
	return 0;
}

int
iTerminateThread(int tid)
{
	(void)tid;
	return 0;
}

int
DisableDispatchThread(void)
{
	return 0;
}

int
EnableDispatchThread(void)
{
	return 0;
}

int
ChangeThreadPriority(int tid, int prio)
{
	(void)tid; (void)prio;
	return 0;
}

int
iChangeThreadPriority(int tid, int prio)
{
	(void)tid; (void)prio;
	return 0;
}

int
RotateThreadReadyQueue(int prio)
{
	(void)prio;
	return 0;
}

int
iRotateThreadReadyQueue(int prio)
{
	(void)prio;
	return 0;
}

int
ReleaseWaitThread(int tid)
{
	(void)tid;
	return 0;
}

int
iReleaseWaitThread(int tid)
{
	(void)tid;
	return 0;
}

int
GetThreadId(void)
{
	return 1;
}

int
ReferThreadStatus(int tid, struct ThreadParam *info)
{
	(void)tid; (void)info;
	return 0;
}

int
iReferThreadStatus(int tid, struct ThreadParam *info)
{
	(void)tid; (void)info;
	return 0;
}

int
SleepThread(void)
{
	return 0;
}

int
WakeupThread(int tid)
{
	(void)tid;
	return 0;
}

int
iWakeupThread(int tid)
{
	(void)tid;
	return 0;
}

int
CancelWakeupThread(int tid)
{
	(void)tid;
	return 0;
}

int
iCancelWakeupThread(int tid)
{
	(void)tid;
	return 0;
}

int
SuspendThread(int tid)
{
	(void)tid;
	return 0;
}

int
iSuspendThread(int tid)
{
	(void)tid;
	return 0;
}

int
ResumeThread(int tid)
{
	(void)tid;
	return 0;
}

int
iResumeThread(int tid)
{
	(void)tid;
	return 0;
}

int
JoinThread(int tid)
{
	(void)tid;
	return 0;
}

int
RFU060(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU061(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU062(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
ChangeThreadStack(int tid, void *stack, int stack_size)
{
	(void)tid; (void)stack; (void)stack_size;
	return 0;
}

int
CreateSema(struct SemaParam *param)
{
	(void)param;
	return -1;
}

int
DeleteSema(int sid)
{
	(void)sid;
	return -1;
}

int
SignalSema(int sid)
{
	(void)sid;
	return -1;
}

int
iSignalSema(int sid)
{
	(void)sid;
	return -1;
}

int
WaitSema(int sid)
{
	(void)sid;
	return -1;
}

int
PollSema(int sid)
{
	(void)sid;
	return -1;
}

int
iPollSema(int sid)
{
	(void)sid;
	return -1;
}

int
ReferSemaStatus(int sid, struct SemaParam *info)
{
	(void)sid; (void)info;
	return 0;
}

int
iReferSemaStatus(int sid, struct SemaParam *info)
{
	(void)sid; (void)info;
	return 0;
}

int
RFU073(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU074(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU075(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU076(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU077(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU078(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU079(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU080_CreateEventFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU081_DeleteEventFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU082_SetEventFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU083_iSetEventFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU084_ClearEventFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU085_iClearEventFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU086_WaitEvnetFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU087_PollEvnetFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU088_iPollEvnetFlag(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU089_ReferEventFlagStatus(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU090_iReferEventFlagStatus(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU091(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU092(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU093(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU094(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU095(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

void *
KSeg0(void *addr)
{
	(void)addr;
	return (void *)0;
}

int
EnableCache(void)
{
	return 0;
}

int
DisableCache(void)
{
	return 0;
}

uint32_t
GetCop0(int reg)
{
	(void)reg;
	return 0;
}

void
FlushCache(int mode)
{
	(void)mode;
}

int
CpuConfig(int mode)
{
	(void)mode;
	return 0;
}

uint32_t
iGetCop0(int reg)
{
	(void)reg;
	return 0;
}

void
iFlushCache(int mode)
{
	(void)mode;
}

int
iCpuConfig(int mode)
{
	(void)mode;
	return 0;
}

int
RFU107(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
SetCPUTimerHandler(int comp, void (*handler)(void))
{
	(void)comp; (void)handler;
	return 0;
}

int
SetCPUTimer(int comp)
{
	(void)comp;
	return 0;
}

uint32_t
ForceRead(void *addr)
{
	(void)addr;
	return 0;
}

void
ForceWrite(void *addr, uint32_t data)
{
	(void)addr; (void)data;
}

uint64_t
GsGetIMR(void)
{
	return 0;
}

uint64_t
GsPutIMR(uint64_t imr)
{
	(void)imr;
	return 0;
}

int
RFU114(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU115(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

int
RFU116(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

void
print(const char *s)
{
	(void)s;
}

int
sceSifDmaStat(int id)
{
	(void)id;
	return -1;
}

int
sceSifSetDma(void *sdd, int len)
{
	(void)sdd; (void)len;
	return 0;
}

unsigned int
isceSifSetDma(void *sdd, int len)
{
	(void)sdd; (void)len;
	return 0;
}

void
sceSifSetDChain(void)
{
}

void
isceSifSetDChain(void)
{
}

unsigned int
sceSifSetReg(unsigned int reg, unsigned int val)
{
	(void)reg; (void)val;
	return 0;
}

unsigned int
sceSifGetReg(unsigned int reg)
{
	(void)reg;
	return 0;
}

int
SetHeap(int flag, void *unused)
{
	(void)flag; (void)unused;
	return 0;
}

int
Deci2Call(int func, void *param)
{
	(void)func; (void)param;
	return -1;
}

int
PSMode(void)
{
	return 0;
}

int
MachineType(void)
{
	return 0;
}

int
GetMemorySize(void)
{
	return 0;
}

#else

/* syscall 0: _fs_sc0(0) compiles the immediate load as `move $3,$zero'
 * (gcc's usual shortcut for loading a literal 0) where the reference
 * uses `li $3,0' (addiu) -- same value, different encoding.  Written
 * out by hand instead of through the shared helper to force the `li'
 * form and match. */
void
RFU000_FullReset(void)
{
	__asm__ volatile("li $3, 0\n\tsyscall" ::: "$2", "$3", "memory");
}

void
ResetEE(int mode)
{
	_fs_sc1(1, (int)mode);
}

int
SetGsCrt(short inter, short omode, short ffmode)
{
	return _fs_sc3(2, (int)inter, (int)omode, (int)ffmode);
}

int
RFU003(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(3, (int)a0, (int)a1, (int)a2, (int)a3);
}

/* No safety loop after the syscall, unlike the SKY branch above: this
 * is 1.0's own 4-instruction shape, byte-exact against the reference,
 * and syscall 4 genuinely does not return on real hardware. */
__attribute__((noreturn)) void
Exit(int n)
{
	_fs_sc1(4, (int)n);
}

int
RFU005(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(5, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
Load(const char *path, int argc, char *argv[])
{
	return _fs_sc3(6, (int)path, (int)argc, (int)argv);
}

int
Exec(int gp, void *entry, int argc, char *argv[])
{
	return _fs_sc4(7, (int)gp, (int)entry, (int)argc, (int)argv);
}

int
RFU008(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(8, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU009(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(9, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
AddSbusIntcHandler(int cause, int (*handler)(int), int next)
{
	return _fs_sc3(10, (int)cause, (int)handler, (int)next);
}

int
RemoveSbusIntcHandler(int cause, int hid)
{
	return _fs_sc2(10, (int)cause, (int)hid);
}

int
Interrupt2Iop(int cause)
{
	return _fs_sc1(12, (int)cause);
}

int
SetVTLBRefillHandler(int cause, void (*handler)(void))
{
	return _fs_sc2(13, (int)cause, (int)handler);
}

int
SetVCommonHandler(int cause, void (*handler)(void))
{
	return _fs_sc2(14, (int)cause, (int)handler);
}

int
SetVInterruptHandler(int cause, void (*handler)(void))
{
	return _fs_sc2(15, (int)cause, (int)handler);
}

int
AddIntcHandler(int intc, int (*handler)(int), int next)
{
	return _fs_sc3(16, (int)intc, (int)handler, (int)next);
}

int
RemoveIntcHandler(int intc, int hid)
{
	return _fs_sc2(17, (int)intc, (int)hid);
}

int
AddDmacHandler(int dmac, int (*handler)(int), int next)
{
	return _fs_sc3(18, (int)dmac, (int)handler, (int)next);
}

int
RemoveDmacHandler(int dmac, int hid)
{
	return _fs_sc2(19, (int)dmac, (int)hid);
}

int
EnableIntc(int intc)
{
	return _fs_sc1(20, (int)intc);
}

int
DisableIntc(int intc)
{
	return _fs_sc1(21, (int)intc);
}

int
EnableDmac(int dmac)
{
	return _fs_sc1(22, (int)dmac);
}

int
DisableDmac(int dmac)
{
	return _fs_sc1(23, (int)dmac);
}

int
SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	return _fs_sc3(24, (int)time, (int)handler, (int)arg);
}

int
ReleaseAlarm(int id)
{
	return _fs_sc1(25, (int)id);
}

int
iEnableIntc(int intc)
{
	return _fs_sc1(-26, (int)intc);
}

int
iDisableIntc(int intc)
{
	return _fs_sc1(-27, (int)intc);
}

int
iEnableDmac(int dmac)
{
	return _fs_sc1(-28, (int)dmac);
}

int
iDisableDmac(int dmac)
{
	return _fs_sc1(-29, (int)dmac);
}

int
iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	return _fs_sc3(-30, (int)time, (int)handler, (int)arg);
}

int
iReleaseAlarm(int id)
{
	return _fs_sc1(-31, (int)id);
}

int
CreateThread(struct ThreadParam *param)
{
	return _fs_sc1(32, (int)param);
}

int
DeleteThread(int tid)
{
	return _fs_sc1(33, (int)tid);
}

int
StartThread(int tid, void *arg)
{
	return _fs_sc2(34, (int)tid, (int)arg);
}

/* No safety loop after the syscall, unlike the SKY branch above: this
 * is 1.0's own 4-instruction shape, byte-exact against the reference,
 * and syscall 35 genuinely does not return on real hardware. */
__attribute__((noreturn)) void
ExitThread(void)
{
	_fs_sc0(35);
}

void
ExitDeleteThread(void)
{
	_fs_sc0(36);
}

int
TerminateThread(int tid)
{
	return _fs_sc1(37, (int)tid);
}

int
iTerminateThread(int tid)
{
	return _fs_sc1(-38, (int)tid);
}

int
DisableDispatchThread(void)
{
	return _fs_sc0(39);
}

int
EnableDispatchThread(void)
{
	return _fs_sc0(40);
}

int
ChangeThreadPriority(int tid, int prio)
{
	return _fs_sc2(41, (int)tid, (int)prio);
}

int
iChangeThreadPriority(int tid, int prio)
{
	return _fs_sc2(-42, (int)tid, (int)prio);
}

int
RotateThreadReadyQueue(int prio)
{
	return _fs_sc1(43, (int)prio);
}

int
iRotateThreadReadyQueue(int prio)
{
	return _fs_sc1(-44, (int)prio);
}

int
ReleaseWaitThread(int tid)
{
	return _fs_sc1(45, (int)tid);
}

int
iReleaseWaitThread(int tid)
{
	return _fs_sc1(-46, (int)tid);
}

int
GetThreadId(void)
{
	return _fs_sc0(47);
}

int
ReferThreadStatus(int tid, struct ThreadParam *info)
{
	return _fs_sc2(48, (int)tid, (int)info);
}

int
iReferThreadStatus(int tid, struct ThreadParam *info)
{
	return _fs_sc2(-49, (int)tid, (int)info);
}

int
SleepThread(void)
{
	return _fs_sc0(50);
}

int
WakeupThread(int tid)
{
	return _fs_sc1(51, (int)tid);
}

int
iWakeupThread(int tid)
{
	return _fs_sc1(-52, (int)tid);
}

int
CancelWakeupThread(int tid)
{
	return _fs_sc1(53, (int)tid);
}

int
iCancelWakeupThread(int tid)
{
	return _fs_sc1(-54, (int)tid);
}

int
SuspendThread(int tid)
{
	return _fs_sc1(55, (int)tid);
}

int
iSuspendThread(int tid)
{
	return _fs_sc1(-56, (int)tid);
}

int
ResumeThread(int tid)
{
	return _fs_sc1(57, (int)tid);
}

int
iResumeThread(int tid)
{
	return _fs_sc1(-58, (int)tid);
}

int
JoinThread(int tid)
{
	return _fs_sc1(59, (int)tid);
}

int
RFU060(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(60, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU061(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(61, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU062(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(62, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
ChangeThreadStack(int tid, void *stack, int stack_size)
{
	return _fs_sc3(63, (int)tid, (int)stack, (int)stack_size);
}

int
CreateSema(struct SemaParam *param)
{
	return _fs_sc1(64, (int)param);
}

int
DeleteSema(int sid)
{
	return _fs_sc1(65, (int)sid);
}

int
SignalSema(int sid)
{
	return _fs_sc1(66, (int)sid);
}

int
iSignalSema(int sid)
{
	return _fs_sc1(-67, (int)sid);
}

int
WaitSema(int sid)
{
	return _fs_sc1(68, (int)sid);
}

int
PollSema(int sid)
{
	return _fs_sc1(69, (int)sid);
}

int
iPollSema(int sid)
{
	return _fs_sc1(-70, (int)sid);
}

int
ReferSemaStatus(int sid, struct SemaParam *info)
{
	return _fs_sc2(71, (int)sid, (int)info);
}

int
iReferSemaStatus(int sid, struct SemaParam *info)
{
	return _fs_sc2(-72, (int)sid, (int)info);
}

int
RFU073(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(73, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU074(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(74, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU075(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(75, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU076(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(76, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU077(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(77, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU078(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(78, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU079(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(79, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU080_CreateEventFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(80, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU081_DeleteEventFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(81, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU082_SetEventFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(82, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU083_iSetEventFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(-83, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU084_ClearEventFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(84, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU085_iClearEventFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(-85, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU086_WaitEvnetFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(86, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU087_PollEvnetFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(87, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU088_iPollEvnetFlag(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(-88, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU089_ReferEventFlagStatus(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(89, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU090_iReferEventFlagStatus(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(-90, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU091(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(91, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU092(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(92, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU093(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(93, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU094(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(94, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU095(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(95, (int)a0, (int)a1, (int)a2, (int)a3);
}

void *
KSeg0(void *addr)
{
	return (void *)_fs_sc1(96, (int)addr);
}

int
EnableCache(void)
{
	return _fs_sc0(97);
}

int
DisableCache(void)
{
	return _fs_sc0(98);
}

uint32_t
GetCop0(int reg)
{
	return _fs_sc1(99, (int)reg);
}

void
FlushCache(int mode)
{
	_fs_sc1(100, (int)mode);
}

int
CpuConfig(int mode)
{
	return _fs_sc1(102, (int)mode);
}

uint32_t
iGetCop0(int reg)
{
	return _fs_sc1(-103, (int)reg);
}

void
iFlushCache(int mode)
{
	_fs_sc1(-104, (int)mode);
}

int
iCpuConfig(int mode)
{
	return _fs_sc1(-106, (int)mode);
}

int
RFU107(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(107, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
SetCPUTimerHandler(int comp, void (*handler)(void))
{
	return _fs_sc2(108, (int)comp, (int)handler);
}

int
SetCPUTimer(int comp)
{
	return _fs_sc1(109, (int)comp);
}

uint32_t
ForceRead(void *addr)
{
	return _fs_sc1(110, (int)addr);
}

void
ForceWrite(void *addr, uint32_t data)
{
	_fs_sc2(111, (int)addr, (int)data);
}

uint64_t
GsGetIMR(void)
{
	return _fs_sc0_64(112);
}

uint64_t
GsPutIMR(uint64_t imr)
{
	return _fs_sc1_64(113, imr);
}

int
RFU114(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(114, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU115(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(115, (int)a0, (int)a1, (int)a2, (int)a3);
}

int
RFU116(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(116, (int)a0, (int)a1, (int)a2, (int)a3);
}

void
print(const char *s)
{
	_fs_sc1(117, (int)s);
}

int
sceSifDmaStat(int id)
{
	return _fs_sc1(118, (int)id);
}

int
sceSifSetDma(void *sdd, int len)
{
	return _fs_sc2(119, (int)sdd, (int)len);
}

unsigned int
isceSifSetDma(void *sdd, int len)
{
	return _fs_sc2(-119, (int)sdd, (int)len);
}

void
sceSifSetDChain(void)
{
	_fs_sc0(120);
}

void
isceSifSetDChain(void)
{
	_fs_sc0(-120);
}

unsigned int
sceSifSetReg(unsigned int reg, unsigned int val)
{
	return _fs_sc2(121, (int)reg, (int)val);
}

unsigned int
sceSifGetReg(unsigned int reg)
{
	return _fs_sc1(122, (int)reg);
}

int
SetHeap(int flag, void *unused)
{
	return _fs_sc2(123, (int)flag, (int)unused);
}

int
Deci2Call(int func, void *param)
{
	return _fs_sc2(124, (int)func, (int)param);
}

int
PSMode(void)
{
	return _fs_sc0(125);
}

int
MachineType(void)
{
	return _fs_sc0(126);
}

int
GetMemorySize(void)
{
	return _fs_sc0(127);
}

#endif
