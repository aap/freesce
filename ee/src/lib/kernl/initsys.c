/* initsys.o -- _InitSys: kernel environment initialisation.  NEW member
 * at 2.4, no 1.0/2.0 counterpart, at its genuine 2.4.2 shape
 * (DTL-S2324, "PsIIlibkernl2420"); the previous InitSys.c stub, a
 * freesce placeholder no-op, was retired by this file.
 *
 * _InitSys is crt0's entry into the whole patch machinery: it creates
 * the two libc semaphores (__sce_sema_id/__sce_eh_sema_id), runs
 * GetSystemCallTableEntry, and then the other members' Init hooks
 * (InitAlarm -- inside intr.o at this vintage -- InitThread,
 * InitExecPS2, and a tail call into InitTLBFunctions).
 *
 * The syscall-table discovery is still embryonic at 2.4.2:
 * GetSystemCallTableEntry installs this object's own kFindAddress as
 * the handler for kernel syscall 131 via setup (116), then calls it
 * through FindAddress (syscall 131 -- i.e. kFindAddress running in
 * kernel mode) to scan kernel RAM from 0x80000000 for the installed
 * handler pointer itself; slot - 4*131 is the syscall table base.
 * Faithfully reproduced quirks of this vintage: the scan has NO upper
 * bound and NO false-positive cross-check (2.5's rebuild adds both,
 * plus a second probe via an installed kernel-memcpy -- that version
 * of this file is in git history, b2fa246, and its
 * GetSystemCallEntry/Copy/kCopy machinery), the computed table base
 * is RETURNED but never stored -- nothing in this object ever writes
 * _SyscallEntry -- and the exported _setup(num, handler), which
 * installs a handler and returns &table[num] on top of _SyscallEntry,
 * is therefore only usable if something else filled that variable in.
 *
 * Reversed from SDK 2.4.2's libkernl.a(initsys.o); parity compiler
 * 2.9-ee-991111 (make kernl-check).
 */
#include "libkernl.h"
#include "eekernel.h"

static u_int *kFindAddress(u_int code);
static void setup(int num, void *handler);

/* Three words at this vintage: {syscall number, handler, spare}. */
struct sysent {
	int   val;
	void *addr;
	int   spare;
};

static struct sysent SysEntry[1] = {
	{ 0x83, kFindAddress, 0 },
};

int __sce_sema_id = 0;
int __sce_eh_sema_id = 0;
int _SyscallEntry = 0;

#ifdef FREESCE_SKY_STUBS

/* No kernel below us on the simulator: nothing to patch, no syscall
 * table to find, and the previous InitSys.c stub was a no-op on both
 * flavours -- keep the SKY side that way (the two semaphore ids stay
 * 0; nothing on the SKY side waits on them). */

int *
_setup(int num, void *handler)
{
	(void)num; (void)handler;
	return 0;
}

/* referenced by SysEntry's initializer; never called on SKY */
static u_int *
kFindAddress(u_int code)
{
	(void)code;
	return 0;
}

static void
setup(int num, void *handler)
{
	(void)num; (void)handler;
}

void
_InitSys(void)
{
	/* keep the SKY-side statics referenced so the shared SysEntry
	 * table can point at them without warnings */
	setup(SysEntry[0].val, SysEntry[0].addr);
}

#else

static void
supplement_crt0(void)
{
	struct SemaParam sema, eh_sema;

	sema.maxCount = 1;
	sema.initCount = 1;
	eh_sema.maxCount = 1;
	eh_sema.initCount = 1;
	__sce_sema_id = CreateSema(&sema);
	__sce_eh_sema_id = CreateSema(&eh_sema);
}

/* Installed INTO the kernel as the handler for syscall 131: scans
 * kernel RAM for a word equal to `code', unbounded (see the file
 * header). */
static u_int *
kFindAddress(u_int code)
{
	u_int *p = (u_int *)0x80000000;

	while (*p != code)
		p++;
	return p;
}

static u_int
FindAddress(u_int code)
{
	return _fs_sc1(131, (int)code);
}

static u_int
GetSystemCallTableEntry(void)
{
	struct sysent *sp = SysEntry;

	setup(SysEntry[0].val, sp->addr);
	return FindAddress((u_int)kFindAddress) - 0x83 * 4;
}

static void
setup(int num, void *handler)
{
	_fs_sc2(116, num, (int)handler);
}

/* Exported: install `handler' at kernel syscall vector `num' and
 * return that vector's table slot (relies on _SyscallEntry -- see the
 * file header). */
int *
_setup(int num, void *handler)
{
	_fs_sc2(116, num, (int)handler);
	return (int *)(_SyscallEntry + (num << 2));
}

void
_InitSys(void)
{
	supplement_crt0();
	GetSystemCallTableEntry();
	InitAlarm();
	InitThread();
	InitExecPS2();
	InitTLBFunctions();
}

#endif
