/* initsys.o -- _InitSys: kernel environment initialisation.  NEW member
 * at 2.4, no 1.0/2.0 counterpart (the previous InitSys.c stub, a
 * freesce placeholder no-op, is retired by this file).
 *
 * _InitSys is crt0's entry into the whole patch machinery: it creates
 * the two libc semaphores (__sce_sema_id/__sce_eh_sema_id), locates
 * the kernel's syscall table, and then runs the other members' Init
 * hooks (InitAlarm/InitThread/InitExecPS2/InitTLBFunctions).
 *
 * The syscall-table discovery is the clever part.  setup (syscall 116,
 * SetSyscall -- same trampoline alarm.c/libosd.c use) installs this
 * object's own kCopy and kFindAddress as the handlers for syscalls 90
 * and 131.  FindAddress (syscall 131) is then kFindAddress running in
 * kernel mode: it scans kernel RAM [0x80000000,0x80080000) for a word
 * equal to a given value.  Scanning for the two just-installed handler
 * POINTERS finds the table slots holding them, and slot - 4*number
 * gives the table base -- computed independently from both slots and
 * cross-checked, advancing past false positives until both
 * derivations agree.  The result lands in _SyscallEntry, which
 * GetSystemCallEntry then reads via Copy (syscall 90 = kCopy in
 * kernel mode, i.e. a kernel-memory memcpy).
 *
 * Reversed from SDK 2.4's libkernl.a(initsys.o); parity compiler
 * 2.9-ee-991111 (the SDK's own shipped tool_chain, and freesce's
 * installed toolchain -- so the shipped build of this member is
 * byte-exact too): 9/9 functions EXACT, .data EXACT.  Two vintage
 * notes from the landing: _InitSys's final InitTLBFunctions call is a
 * frame-ful sibling call which 991111 DOES emit here -- refining the
 * older toolchain note that 991111's calls.c gate refuses them (that
 * held for 1.0's serialPutchar probe, it is not unconditional); and
 * kCopy's loop-closing bnez keeps its delay slot as a nop under
 * 991111 where 990721 hoists the pointer increment into it -- a
 * clean 990721-vs-991111 reorg delta worth knowing for the rest of
 * Milestone 2 (990721 gets 5/9 of this member at best).
 */
#include "libkernl.h"
#include "eekernel.h"

static int kCopy(uint32_t *dst, const uint32_t *src, uint32_t len);
static uint32_t *kFindAddress(uint32_t *start, uint32_t *end, uint32_t code);

struct sysent {
	int   val;
	void *addr;
};

static int _SyscallEntry = 0;

static struct sysent SysEntry[2] = {
	{ 0x83, kFindAddress },
	{ 0x5a, kCopy },
};

int __sce_sema_id = 0;
int __sce_eh_sema_id = 0;

#ifdef FREESCE_SKY_STUBS

/* No kernel below us on the simulator: nothing to patch, no syscall
 * table to find, and the previous InitSys.c stub was a no-op on both
 * flavours -- keep the SKY side that way (the two semaphore ids stay
 * 0; nothing on the SKY side waits on them). */

int
GetSystemCallEntry(int no)
{
	(void)no;
	return 0;
}

void
_InitSys(void)
{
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

static int
Copy(void *dst, const void *src, int len)
{
	return _fs_sc3(90, (int)dst, (int)src, len);
}

/* kCopy/kFindAddress are installed INTO the kernel as syscall handlers
 * (see the header): they run in kernel mode where dst/the scanned
 * range are writable/readable, which is the whole point. */
static int
kCopy(uint32_t *dst, const uint32_t *src, uint32_t len)
{
	uint32_t i, n = len >> 2;

	i = 0;
	if (n) {
		do {
			*dst++ = *src++;
			i++;
		} while (i < n);
	}
	return 0;
}

static uint32_t *
kFindAddress(uint32_t *start, uint32_t *end, uint32_t code)
{
	while (*start != code && start < end)
		start++;
	if (start >= end)
		start = 0;
	return start;
}

static uint32_t
FindAddress(uint32_t start, uint32_t end, void *code)
{
	return _fs_sc3(131, (int)start, (int)end, (int)code);
}

int
GetSystemCallEntry(int no)
{
	int ent;

	Copy(&ent, (int *)_SyscallEntry + no, 4);
	return ent;
}

static int setup(int a0, void *a1);

static void
InitSystemCallTableAddress(void)
{
	uint32_t fa, fc;	/* found slot addresses for 0x83/0x5a */
	uint32_t ta, tc;	/* table base derived from each */

	setup(SysEntry[0].val, SysEntry[0].addr);
	setup(SysEntry[1].val, SysEntry[1].addr);
	fa = FindAddress(0x80000000, 0x80080000, kFindAddress);
	fc = FindAddress(0x80000000, 0x80080000, kCopy);
	ta = fa - 0x83 * 4;
	tc = fc - 0x5a * 4;
	if (ta != tc) {
		do {
			if (ta < tc) {
				fa = FindAddress(fa + 4, 0x80080000, kFindAddress);
				ta = fa - 0x83 * 4;
			} else {
				fc = FindAddress(fc + 4, 0x80080000, kCopy);
				tc = fc - 0x5a * 4;
			}
		} while (ta != tc);
	}
	_SyscallEntry = ta;
}

static int
setup(int a0, void *a1)
{
	return _fs_sc2(116, a0, (int)a1);
}

void
_InitSys(void)
{
	supplement_crt0();
	InitSystemCallTableAddress();
	InitAlarm();
	InitThread();
	InitExecPS2();
	InitTLBFunctions();
}

#endif
