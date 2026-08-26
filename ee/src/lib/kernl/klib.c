/* klib.c -- 2.0's kernel API: 122 raw syscall wrappers in one object,
 * `li $v1,N; syscall; jr $ra' (SCE's own `nop' delay slot) with nothing
 * else -- no argument marshalling beyond what the o32 calling convention
 * already does for free, since a0-a3 pass straight through to the
 * syscall untouched.  See _fs_scN in libkernl.h.  Carryover member,
 * 0/9 byte-identical to 1.0's shape -- rebuilt in place, same policy as
 * glue.c/deci2.c/tty.c/sifcmd.c/sifrpc.c.  See LIBKERNL-PLAN.md's
 * Milestone 1.5 klib.o RESULTS; the 1.0-vintage version of this file
 * (127/130 byte-exact against DTL-S12000) is in git history.
 *
 * SyncDCache/iSyncDCache are gone from klib.o's own raw table
 * entirely at 2.0+ (cache.c has real logic, no raw stand-in slot
 * survives).  EnableIntc/DisableIntc/EnableDmac/DisableDmac and their
 * i-variants are still raw slots in the real object, under
 * underscore-prefixed names (_EnableIntc etc.) that intr.c's real
 * DIntr/EIntr-bracketed public-named wrappers call down into;
 * _iRotateThreadReadyQueue/_iWakeupThread/_iSuspendThread are the
 * same deal for thread.c, and sceSifStopDma (slot 107) is a plain raw
 * syscall with no wrapper.  Milestone 1.5 shipped these 12 as their
 * own tiny KERNLFUNCS members; the 2.4.2 retarget absorbed them back
 * HERE (files deleted, in git history) because the genuine 2.4.2
 * klib.o carries all 12 in its own table -- relocaudit's ONLY-IN-REF
 * check is what flagged the layout gap.
 *
 * 6 more names (AddIntcHandler2, AddDmacHandler2, EndOfHeap,
 * SetVSyncFlag, iGsPutIMR, isceSifDmaStat) used to live in their own
 * per-function files -- pre-RE convenience splits from freesce's
 * initial import, not Milestone 1.5 decisions -- and are absorbed back
 * into this file for the 2.0 rebuild (files deleted, in git history),
 * the same policy 1.0's own landing used for its 29 absorbed files.
 *
 * 2 more names (iFlushCache, FlushCache) have a sibling in
 * ../2.4-forward/ with genuinely different, later-SDK behaviour (a
 * renumbered syscall) -- that directory is not built and not in
 * VPATH, so this file's plain syscall is what actually ships for
 * those two names today.  See issues.txt for the full breakdown and
 * ../2.4-forward/README.md for why those sources are worth keeping
 * around.
 *
 * PARTIAL 2.4 diff-forward (Milestone 2, in progress -- see
 * LIBKERNL-PLAN.md's STATUS TABLE): confirmed via extracted-object
 * diff against the real /usr/local/sce_24 klib.o (138 names, all still
 * plain 4-instruction raw trampolines, same object layout convention).
 * Landed here: SetAlarm/ReleaseAlarm/iSetAlarm/iReleaseAlarm move back
 * into klib.o itself, renumbered 252/253/-254/-255 (1.0/2.0's
 * 24/25/-30/-31 are gone outright, not reused) -- intr.c's real
 * DIntr/EIntr-bracketed wrappers for these four are gone at 2.4 too,
 * confirmed absent from the real intr.o, so the split that used to
 * justify _SetAlarm.c/_iSetAlarm.c/_ReleaseAlarm.c/_iReleaseAlarm.c as
 * their own tiny members no longer applies -- those four files are
 * retired (git history has them).  `_InitTLB` (130) is new with no
 * older counterpart at all.  `iSuspendThread` (-56) also renames to
 * `_iSuspendThread`, same deal as `_iWakeupThread`/
 * `_iRotateThreadReadyQueue` (raw slot here, real public wrapper in
 * thread.c -- see that file's own header comment).
 * Exit/LoadExecPS2/ExecPS2/ExecOSD renamed to _Exit/_LoadExecPS2/
 * _ExecPS2/_ExecOSD (same slots) when exit.o's real SetArg/
 * TerminateLibrary logic landed and took over the public names -- see
 * exit.c.  print renamed to _print (slot 117 unchanged) once glue.o's
 * own 2.4 pass had already dropped the last caller of the public name
 * (the real 2.4 glue.o has no print relocation, and no member exports
 * a public print wrapper) -- that completes every klib.o name change
 * the 2.4 reference calls for.
 *
 * Renamed at 2.0, same slot: Load->LoadExecPS2 (6), Exec->ExecPS2 (7),
 * ForceRead->SetOsdConfigParam2 (110), ForceWrite->GetOsdConfigParam2
 * (111), SetHeap->ExecOSD (123).  Demoted back to an anonymous RFU
 * slot: ChangeThreadStack (63) -> RFU063.  Newly named, previously
 * RFU074-079/092-095/114: SetOsdConfigParam/GetOsdConfigParam/
 * GetGsHParam/GetGsVParam/SetGsHParam/SetGsVParam, EnableIntcHandler/
 * DisableIntcHandler/EnableDmacHandler/DisableDmacHandler (+4 brand
 * new i-variants, no 1.0 RFU stand-in existed for those), SetPgifHandler.
 * New i-variant with no 1.0 counterpart at all: iGsGetIMR.  Real bug
 * fixed, not a cosmetic residual: 1.0's RemoveSbusIntcHandler shared
 * AddSbusIntcHandler's syscall slot (10) -- confirmed from 1.0's own
 * klib.o, not assumed -- 2.0 gives it its own slot, 11.
 *
 * Signatures for the newly-named 2.0 entries come from eekernel.h,
 * cross-checked against ps2sdk's independently-written kernel.h (the
 * wrapper's compiled bytes do not depend on the signature, so this
 * only matters for callers, not byte-parity).  The untouched RFUnnn
 * placeholder slots keep the existing generic 4-int fallback.
 *
 * Reconstructed from SCE's 2.0 klib.o (DTL-S12010).
 */
#include "libkernl.h"

/* eeloadfile.o's _lf_version() reads bytes 12..15 of this to
 * version-check against the IOP loadfile.irx server -- see
 * "Milestone 1.5 eeloadfile.o RESULTS" in LIBKERNL-PLAN.md.  This is
 * klib.o's ENTIRE .data section at 2.0 (16 bytes): 1.0's own two-
 * string versionID blob (37 bytes, "versionID:0.30:k0.6.0\0
 * PsIIlibkernl100") is gone.  Used to live in its own link shim,
 * klibinfo20.c, while this file stayed 1.0-vintage; moved in now that
 * the full rebuild has happened, per that shim's own comment.
 *
 * 2.4: the real klib.o's .data reads "PsIIlibkernl2540", not "...2400"
 * (confirmed via objdump -s against /usr/local/sce_24's klib.o) --
 * consistent with SDK24-PLAN.md's "mixed tree" caveat about this
 * reference disc (2.4.3 readmes + 2.5-era crt0.s/app.cmd already
 * found there); this looks like one more spot the disc's own content
 * is already 2.5-vintage rather than a clean 2.4.0. Reproduced as
 * found in the reference either way, same policy as every other byte
 * in this file. */
char __ps2_klibinfo__[16] = "PsIIlibkernl2420";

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
_Exit(int n)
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

__attribute__((noreturn)) void
_LoadExecPS2(const char *path, int argc, char *argv[])
{
	(void)path; (void)argc; (void)argv;
	for(;;)
		;
}

int
_ExecPS2(void *entry, void *gp, int num_args, char *args[])
{
	(void)entry; (void)gp; (void)num_args; (void)args;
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
AddIntcHandler2(int intc, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	(void)intc; (void)handler; (void)next; (void)arg;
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
AddDmacHandler2(int dmac, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	(void)dmac; (void)handler; (void)next; (void)arg;
	return 0;
}

int
RemoveDmacHandler(int dmac, int hid)
{
	(void)dmac; (void)hid;
	return 0;
}

int
_EnableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
_DisableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
_EnableDmac(int dmac)
{
	(void)dmac;
	return 0;
}

int
_DisableDmac(int dmac)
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
_iEnableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
_iDisableIntc(int intc)
{
	(void)intc;
	return 0;
}

int
_iEnableDmac(int dmac)
{
	(void)dmac;
	return 0;
}

int
_iDisableDmac(int dmac)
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
_iRotateThreadReadyQueue(int prio)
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
_iWakeupThread(int tid)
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
_iSuspendThread(int tid)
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

/* crt0_sky sets up a fixed heap; report the same limit InitHeap saw --
 * same idiom as EndOfHeap.c had before this file absorbed it. */
void *
EndOfHeap(void)
{
	extern int _end;
	return (void *)((char *)&_end + 0x100000);
}

int
RFU063(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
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

void
SetOsdConfigParam(void *addr)
{
	(void)addr;
}

void
GetOsdConfigParam(void *addr)
{
	(void)addr;
}

void
GetGsHParam(void *addr1, void *addr2, void *addr3)
{
	(void)addr1; (void)addr2; (void)addr3;
}

int
GetGsVParam(void)
{
	return 0;
}

void
SetGsHParam(void *addr1, void *addr2, void *addr3, void *addr4)
{
	(void)addr1; (void)addr2; (void)addr3; (void)addr4;
}

void
SetGsVParam(int arg1)
{
	(void)arg1;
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

void
EnableIntcHandler(uint32_t cause)
{
	(void)cause;
}

void
iEnableIntcHandler(uint32_t cause)
{
	(void)cause;
}

void
DisableIntcHandler(uint32_t cause)
{
	(void)cause;
}

void
iDisableIntcHandler(uint32_t cause)
{
	(void)cause;
}

void
EnableDmacHandler(uint32_t channel)
{
	(void)channel;
}

void
iEnableDmacHandler(uint32_t channel)
{
	(void)channel;
}

void
DisableDmacHandler(uint32_t channel)
{
	(void)channel;
}

void
iDisableDmacHandler(uint32_t channel)
{
	(void)channel;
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
sceSifStopDma(int id)
{
	(void)id;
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

void
SetOsdConfigParam2(void *config, int size, int offset)
{
	(void)config; (void)size; (void)offset;
}

void
GetOsdConfigParam2(void *config, int size, int offset)
{
	(void)config; (void)size; (void)offset;
}

uint64_t
GsGetIMR(void)
{
	return 0;
}

uint64_t
iGsGetIMR(void)
{
	return 0;
}

uint64_t
GsPutIMR(uint64_t imr)
{
	(void)imr;
	return 0;
}

uint64_t
iGsPutIMR(uint64_t imr)
{
	(void)imr;
	return 0;
}

void
SetPgifHandler(void *handler)
{
	(void)handler;
}

/* Nothing raises vblank in the simulator, so report it immediately
 * rather than leave a VSync2-style poll loop waiting on a flag that
 * never sets -- same idiom as SetVSyncFlag.c had before this file
 * absorbed it. */
int
SetVSyncFlag(int *flag0, int *flag1)
{
	if(flag0)
		*flag0 = 1;
	if(flag1)
		*flag1 = 1;
	return 0;
}

int
RFU116(int a0, int a1, int a2, int a3)
{
	(void)a0; (void)a1; (void)a2; (void)a3;
	return 0;
}

void
_print(const char *s)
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
isceSifDmaStat(unsigned int id)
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

__attribute__((noreturn)) void
_ExecOSD(int num_args, char *args[])
{
	(void)num_args; (void)args;
	for(;;)
		;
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

/* New at 2.4, no 1.0/2.0 counterpart at all -- the last slot in the
 * object (confirmed via extracted-object symbol order). Not yet called
 * from anywhere in this tree: exit.o's real TerminateLibrary logic
 * tail-calls it alongside _Exit/_LoadExecPS2/_ExecPS2/_ExecOSD
 * (confirmed via `ar p libkernl.a klib.o | objdump -t` against all
 * five), but exit.o itself hasn't landed yet -- see LIBKERNL-PLAN.md. */
int
_InitTLB(void)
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
_Exit(int n)
{
	_fs_sc1(4, (int)n);
}

int
RFU005(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(5, (int)a0, (int)a1, (int)a2, (int)a3);
}

__attribute__((noreturn)) void
_LoadExecPS2(const char *path, int argc, char *argv[])
{
	_fs_sc3(6, (int)path, (int)argc, (int)argv);
}

int
_ExecPS2(void *entry, void *gp, int num_args, char *args[])
{
	return _fs_sc4(7, (int)entry, (int)gp, (int)num_args, (int)args);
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
	return _fs_sc2(11, (int)cause, (int)hid);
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
AddIntcHandler2(int intc, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	return _fs_sc4(16, (int)intc, (int)handler, (int)next, (int)arg);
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
AddDmacHandler2(int dmac, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	return _fs_sc4(18, (int)dmac, (int)handler, (int)next, (int)arg);
}

int
RemoveDmacHandler(int dmac, int hid)
{
	return _fs_sc2(19, (int)dmac, (int)hid);
}

int
_EnableIntc(int intc)
{
	return _fs_sc1(20, (int)intc);
}

int
_DisableIntc(int intc)
{
	return _fs_sc1(21, (int)intc);
}

int
_EnableDmac(int dmac)
{
	return _fs_sc1(22, (int)dmac);
}

int
_DisableDmac(int dmac)
{
	return _fs_sc1(23, (int)dmac);
}

/* Renumbered at 2.4: 1.0/2.0's syscalls 24/25/-30/-31 are gone from the
 * real object entirely (confirmed via extracted-object diff against
 * DTL-S12010's klib.o -- no slot in that range carries these names or
 * any other at 2.4).  SetAlarm/ReleaseAlarm/iSetAlarm/iReleaseAlarm
 * come back at 252/253/-254/-255 instead, and move back into klib.o
 * itself as plain raw slots -- 2.0's intr.o real DIntr/EIntr-bracketed
 * wrappers for these four are gone too (confirmed: 2.4's real intr.o
 * still has EnableIntc/DisableIntc/EnableDmac/DisableDmac and their
 * i-variants, but none of the alarm functions), so there is no more
 * split to preserve. */
int
SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	return _fs_sc3(252, (int)time, (int)handler, (int)arg);
}

int
ReleaseAlarm(int id)
{
	return _fs_sc1(253, id);
}

int
_iEnableIntc(int intc)
{
	return _fs_sc1(-26, (int)intc);
}

int
_iDisableIntc(int intc)
{
	return _fs_sc1(-27, (int)intc);
}

int
_iEnableDmac(int dmac)
{
	return _fs_sc1(-28, (int)dmac);
}

int
_iDisableDmac(int dmac)
{
	return _fs_sc1(-29, (int)dmac);
}

int
iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	return _fs_sc3(-254, (int)time, (int)handler, (int)arg);
}

int
iReleaseAlarm(int id)
{
	return _fs_sc1(-255, id);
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
_iRotateThreadReadyQueue(int prio)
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
_iWakeupThread(int tid)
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
_iSuspendThread(int tid)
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

void *
EndOfHeap(void)
{
	return (void *)_fs_sc0(62);
}

int
RFU063(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(63, (int)a0, (int)a1, (int)a2, (int)a3);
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

void
SetOsdConfigParam(void *addr)
{
	_fs_sc1(74, (int)addr);
}

void
GetOsdConfigParam(void *addr)
{
	_fs_sc1(75, (int)addr);
}

void
GetGsHParam(void *addr1, void *addr2, void *addr3)
{
	_fs_sc3(76, (int)addr1, (int)addr2, (int)addr3);
}

int
GetGsVParam(void)
{
	return _fs_sc0(77);
}

void
SetGsHParam(void *addr1, void *addr2, void *addr3, void *addr4)
{
	_fs_sc4(78, (int)addr1, (int)addr2, (int)addr3, (int)addr4);
}

void
SetGsVParam(int arg1)
{
	_fs_sc1(79, (int)arg1);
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

void
EnableIntcHandler(uint32_t cause)
{
	_fs_sc1(92, (int)cause);
}

void
iEnableIntcHandler(uint32_t cause)
{
	_fs_sc1(-92, (int)cause);
}

void
DisableIntcHandler(uint32_t cause)
{
	_fs_sc1(93, (int)cause);
}

void
iDisableIntcHandler(uint32_t cause)
{
	_fs_sc1(-93, (int)cause);
}

void
EnableDmacHandler(uint32_t channel)
{
	_fs_sc1(94, (int)channel);
}

void
iEnableDmacHandler(uint32_t channel)
{
	_fs_sc1(-94, (int)channel);
}

void
DisableDmacHandler(uint32_t channel)
{
	_fs_sc1(95, (int)channel);
}

void
iDisableDmacHandler(uint32_t channel)
{
	_fs_sc1(-95, (int)channel);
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
sceSifStopDma(int id)
{
	return _fs_sc1(107, (int)id);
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

void
SetOsdConfigParam2(void *config, int size, int offset)
{
	_fs_sc3(110, (int)config, (int)size, (int)offset);
}

void
GetOsdConfigParam2(void *config, int size, int offset)
{
	_fs_sc3(111, (int)config, (int)size, (int)offset);
}

uint64_t
GsGetIMR(void)
{
	return _fs_sc0_64(112);
}

uint64_t
iGsGetIMR(void)
{
	return _fs_sc0_64(-112);
}

uint64_t
GsPutIMR(uint64_t imr)
{
	return _fs_sc1_64(113, imr);
}

uint64_t
iGsPutIMR(uint64_t imr)
{
	return _fs_sc1_64(-113, imr);
}

void
SetPgifHandler(void *handler)
{
	_fs_sc1(114, (int)handler);
}

int
SetVSyncFlag(int *flag0, int *flag1)
{
	return _fs_sc2(115, (int)flag0, (int)flag1);
}

int
RFU116(int a0, int a1, int a2, int a3)
{
	return _fs_sc4(116, (int)a0, (int)a1, (int)a2, (int)a3);
}

void
_print(const char *s)
{
	_fs_sc1(117, (int)s);
}

int
sceSifDmaStat(int id)
{
	return _fs_sc1(118, (int)id);
}

int
isceSifDmaStat(unsigned int id)
{
	return _fs_sc1(-118, (int)id);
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

__attribute__((noreturn)) void
_ExecOSD(int num_args, char *args[])
{
	_fs_sc2(123, (int)num_args, (int)args);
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

int
_InitTLB(void)
{
	return _fs_sc0(130);
}

#endif
