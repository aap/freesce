/* tlbfunc.c -- 2.0 libkernl member tlbfunc.o.  Brand new at 2.0: none
 * of its names exist in 1.0's klib.o at all.
 *
 * Two tiers, exactly SCE's shape:
 *
 *  - the public entry points (PutTLBEntry, SetTLBEntry, GetTLBEntry,
 *    ProbeTLBEntry, ExpandScratchPad, and their i-variants where they
 *    have one) are plain raw syscalls (85..89, negated for the
 *    interrupt-context flavour) -- the same "li $v1,N; syscall" shape
 *    klib.o's own table already uses elsewhere in this tree.
 *  - the k-prefixed static bodies (kPutTLBEntry etc.) are what those
 *    syscalls actually dispatch to: real privileged COP0 TLB read/
 *    write code.  Confirmed only reachable via the syscall-vector
 *    install table InitTLBFunctions builds -- a {number, handler}
 *    pair for slots 84..89 (84 = tlbtrap.o's kExitTLBHandler),
 *    installed one at a time through the raw "SetSyscall" syscall,
 *    116 -- never called directly.  InitTLBFunctions itself is not
 *    part of freesce's own crt0 boot sequence (nothing in this tree
 *    calls it); it is reconstructed here because DTL-S12010's real
 *    tlbfunc.o has it, matching this tree's "exactly SCE's layout"
 *    policy, on the same footing as the exception vectors in
 *    tlbtrap.o that only a real kernel/BIOS boot would ever install.
 *
 * PutTLBEntry's kernel-mode body, kPutTLBEntry, rejects a specific
 * set of EntryHi top-byte "region" values (0x00/0x10/0x20/0x30/0x50/
 * 0x60/0x70 -- i.e. every fixed 16MB-aligned hardware/kernel window
 * SCE reserves) before allowing the write; 0x40 and every non-round
 * top byte are accepted.  0x70 not coincidentally matches
 * kExpandScratchPad's own fixed EntryHi (0x70004000) -- PutTLBEntry
 * is the general "map some memory somewhere" entry, and it may not
 * be used to shadow scratchpad's (or the other six) reserved windows.
 * Confirmed directly from the object's branch table, not guessed.
 *
 * Reversed from DTL-S12010 libkernl.a(tlbfunc.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "libkernl.h"

typedef void (*_fs_tlbrefill_t)(void);
typedef void (*_fs_debughandler_t)(uint32_t, uint32_t, uint32_t, uint32_t,
				   uint32_t, uint128_t *);

/* tlbtrap.o's exception vector bodies -- no header of their own (not
 * public SDK entry points), declared locally the same way kprintf.c/
 * thread.c declare their own not-shared-anywhere-else prototypes. */
extern void kTLBException(void);
extern void kDebugException(void);
extern void kExitTLBHandler(void);

/* Defined here, read by tlbtrap.o's kTLBException/kDebugException
 * (both UND references to these two names, confirmed from that
 * member's own relocations). */
/* Explicitly zero-initialized (not tentative definitions) so they
 * land in .data, matching the reference -- confirmed 'D', not 'B',
 * in its own symbol table. */
_fs_tlbrefill_t    kTLBRefillHandler = 0;
_fs_debughandler_t kDebugHandler[16] = { 0 };

#ifdef FREESCE_SKY_STUBS

/* No kernel on the simulator: no privileged TLB/COP0 access, and
 * nothing ever installs these exception vectors on SKY in the first
 * place (see the file header) -- plain stubs, same reasoning as
 * cache.c/intr.c's SKY branches. */

void DumpTLB(void) { }

void (*SetTLBHandler(void (*handler)(void)))(void)
{
	return handler;
}

void InitTLBFunctions(void) { }

int PutTLBEntry(uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	(void)pm; (void)hi; (void)lo0; (void)lo1;
	return 0;
}

int iPutTLBEntry(uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	(void)pm; (void)hi; (void)lo0; (void)lo1;
	return 0;
}

int
SetTLBEntry(int index, uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	(void)index; (void)pm; (void)hi; (void)lo0; (void)lo1;
	return 0;
}

int
iSetTLBEntry(int index, uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	(void)index; (void)pm; (void)hi; (void)lo0; (void)lo1;
	return 0;
}

int
GetTLBEntry(int index, uint32_t *pm, uint32_t *hi, uint32_t *lo0, uint32_t *lo1)
{
	(void)index; (void)pm; (void)hi; (void)lo0; (void)lo1;
	return 0;
}

int
iGetTLBEntry(int index, uint32_t *pm, uint32_t *hi, uint32_t *lo0, uint32_t *lo1)
{
	(void)index; (void)pm; (void)hi; (void)lo0; (void)lo1;
	return 0;
}

int
ProbeTLBEntry(uint32_t hi, uint32_t *pm, uint32_t *lo0, uint32_t *lo1)
{
	(void)hi; (void)pm; (void)lo0; (void)lo1;
	return 0;
}

int
iProbeTLBEntry(uint32_t hi, uint32_t *pm, uint32_t *lo0, uint32_t *lo1)
{
	(void)hi; (void)pm; (void)lo0; (void)lo1;
	return 0;
}

int ExpandScratchPad(uint32_t size) { (void)size; return 0; }

#else

void
DumpTLB(void)
{
	int wired, i;

	__asm__ volatile("mfc0 %0, $6" : "=r"(wired));
	for (i = 0; i < 48; i++) {
		uint32_t pm, hi, lo0, lo1;

		if (i == wired)
			scePrintf("=========================<wired=%02d>="
				 "========================\n", i);
		__asm__ volatile("mtc0 %0, $0" :: "r"(i));
		__asm__ volatile("sync.p" ::: "memory");
		__asm__ volatile("tlbr" ::: "memory");
		__asm__ volatile("sync.p" ::: "memory");
		__asm__ volatile("mfc0 %0, $2" : "=r"(lo0));
		__asm__ volatile("mfc0 %0, $3" : "=r"(lo1));
		__asm__ volatile("mfc0 %0, $5" : "=r"(pm));
		__asm__ volatile("mfc0 %0, $10" : "=r"(hi));
		scePrintf("idx=%02d: pm=%08x, hi=%08x, lo0=%08x, lo1=%08x\n",
			 i, pm, hi, lo0, lo1);
	}
}

static int
kPutTLBEntry(uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	int idx;

	switch (hi >> 24) {
	case 0x30: case 0x00: case 0x10: case 0x20:
	case 0x50: case 0x60: case 0x70:
		return -1;
	}
	__asm__ volatile(".set noreorder\n\t"
			 "mtc0 %0, $5\n\t"
			 "mtc0 %1, $10\n\t"
			 "mtc0 %2, $2\n\t"
			 "mtc0 %3, $3\n\t"
			 ".set reorder"
			 :: "r"(pm), "r"(hi), "r"(lo0), "r"(lo1));
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile("tlbwr" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile("tlbp" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile(".set noreorder\n\tmfc0 %0, $0\n\t.set reorder"
			 : "=r"(idx));
	return idx;
}

static int
kSetTLBEntry(int index, uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	int wired;

	__asm__ volatile(".set noreorder\n\tmfc0 %0, $6\n\t.set reorder"
			 : "=r"(wired));
	if (index < wired)
		return -1;
	if (index >= 48)
		return -1;
	/* Bundled: back-to-back mtc0 writes to independent COP0
	 * registers pick up a spurious nop apiece if issued as
	 * separate asm statements -- the reference has none between
	 * them, only the sync.p that precedes the actual tlbwi. */
	__asm__ volatile(".set noreorder\n\t"
			 "mtc0 %0, $0\n\t"
			 "mtc0 %1, $5\n\t"
			 "mtc0 %2, $10\n\t"
			 "mtc0 %3, $2\n\t"
			 "mtc0 %4, $3\n\t"
			 ".set reorder"
			 :: "r"(index), "r"(pm), "r"(hi), "r"(lo0), "r"(lo1));
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile("tlbwi" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	return index;
}

static int
kGetTLBEntry(int index, uint32_t *pm, uint32_t *hi, uint32_t *lo0, uint32_t *lo1)
{
	if ((unsigned int)index >= 48)
		return -1;
	__asm__ volatile("mtc0 %0, $0" :: "r"(index));
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile("tlbr" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	/* Bundled read+store, same lever cache.c's _fs_tagaddr()
	 * established: an unbundled "mfc0" whose result is used by the
	 * very next (compiler-generated) instruction picks up a
	 * spurious extra nop the reference doesn't have. */
	__asm__ volatile(".set noreorder\n\t"
			 "mfc0 $2, $5\n\t"
			 "sw $2, %0\n\t"
			 ".set reorder" : "=m"(*pm) :: "$2");
	__asm__ volatile(".set noreorder\n\t"
			 "mfc0 $3, $10\n\t"
			 "sw $3, %0\n\t"
			 ".set reorder" : "=m"(*hi) :: "$3");
	__asm__ volatile(".set noreorder\n\t"
			 "mfc0 $2, $2\n\t"
			 "sw $2, %0\n\t"
			 ".set reorder" : "=m"(*lo0) :: "$2");
	__asm__ volatile(".set noreorder\n\t"
			 "mfc0 $3, $3\n\t"
			 "sw $3, %0\n\t"
			 ".set reorder" : "=m"(*lo1) :: "$3");
	return index;
}

static int
kProbeTLBEntry(uint32_t hi, uint32_t *pm, uint32_t *lo0, uint32_t *lo1)
{
	int idx;

	__asm__ volatile("mtc0 %0, $10" :: "r"(hi));
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile("tlbp" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile("mfc0 %0, $0" : "=r"(idx));
	if (idx < 0)
		return -1;
	__asm__ volatile("tlbr" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile(".set noreorder\n\t"
			 "mfc0 $2, $5\n\t"
			 "sw $2, %0\n\t"
			 ".set reorder" : "=m"(*pm) :: "$2");
	__asm__ volatile(".set noreorder\n\t"
			 "mfc0 $3, $2\n\t"
			 "sw $3, %0\n\t"
			 ".set reorder" : "=m"(*lo0) :: "$3");
	__asm__ volatile(".set noreorder\n\t"
			 "mfc0 $2, $3\n\t"
			 "sw $2, %0\n\t"
			 ".set reorder" : "=m"(*lo1) :: "$2");
	return idx;
}

/* Scratchpad's fixed virtual window. */
#define _FS_SPAD_ENTRYHI 0x70004000u

static int
kExpandScratchPad(uint32_t addr)
{
	uint32_t pm, lo0, lo1;
	int idx;

	if ((addr & 0xfff) != 0)
		return -1;
	if ((addr - 1) > 0x000ffffeu)
		return -1;

	idx = kProbeTLBEntry(_FS_SPAD_ENTRYHI, &pm, &lo0, &lo1);

	if (idx < 0) {
		int wired;

		if (addr == 0)
			return 0;
		__asm__ volatile(".set noreorder\n\tmfc0 %0, $6\n\t.set reorder"
				 : "=r"(wired));
		idx = wired;
		__asm__ volatile("mtc0 %0, $6" :: "r"(wired + 1));
		__asm__ volatile("sync.p" ::: "memory");
	} else if (addr == 0) {
		uint32_t hi = 0xe0010000u + ((uint32_t)(idx - 1) << 13);
		int wired;

		__asm__ volatile(".set noreorder\n\tmfc0 %0, $6\n\t.set reorder"
				 : "=r"(wired));
		__asm__ volatile(".set noreorder\n\t"
				 "mtc0 %0, $6\n\t"
				 "mtc0 %1, $0\n\t"
				 "mtc0 $0, $5\n\t"
				 "mtc0 %2, $10\n\t"
				 "mtc0 $0, $2\n\t"
				 "mtc0 $0, $3\n\t"
				 ".set reorder"
				 :: "r"(wired - 1), "r"(idx), "r"(hi));
		__asm__ volatile("sync.p" ::: "memory");
		__asm__ volatile("tlbwi" ::: "memory");
		__asm__ volatile("sync.p" ::: "memory");
		return 0;
	}

	lo0 = ((addr & 0xfffff000u) >> 6) | 0x1f;
	lo1 = (((addr + 0x1000u) & 0xfffff000u) >> 6) | 0x1f;
	__asm__ volatile(".set noreorder\n\t"
			 "mtc0 %0, $0\n\t"
			 "mtc0 $0, $5\n\t"
			 "mtc0 %1, $10\n\t"
			 "mtc0 %2, $2\n\t"
			 "mtc0 %3, $3\n\t"
			 ".set reorder"
			 :: "r"(idx), "r"(_FS_SPAD_ENTRYHI), "r"(lo0), "r"(lo1));
	__asm__ volatile("sync.p" ::: "memory");
	__asm__ volatile("tlbwi" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	return idx;
}

void (*SetTLBHandler(void (*handler)(void)))(void)
{
	kTLBRefillHandler = handler;
	SetVTLBRefillHandler(1, kTLBException);
	SetVTLBRefillHandler(2, kTLBException);
	SetVTLBRefillHandler(3, kTLBException);
	return handler;
}

void *
SetDebugHandler(int cause,
	       void (*h)(uint32_t, uint32_t, uint32_t, uint32_t,
			uint32_t, uint128_t *))
{
	_fs_debughandler_t *slot;
	void *old;

	if ((unsigned int)(cause - 1) >= 13)
		return (void *)-1;
	slot = &kDebugHandler[cause];
	old = (void *)*slot;
	/* Work around a 990721 codegen bug: without this barrier, the
	 * compiler sinks the load above into only the `< 3' arm (where
	 * it precedes the store below) and drops it from the `else'
	 * arm entirely, returning uninitialized `s0' there -- a real
	 * miscompile the reference's own object doesn't exhibit. */
	__asm__ volatile("" ::: "memory");
	if ((unsigned int)(cause - 1) < 3) {
		*slot = h;
		SetVTLBRefillHandler(cause, kDebugException);
	} else {
		SetVCommonHandler(cause, kDebugException);
	}
	return old;
}

/* raw "SetSyscall"-style syscall, 116: installs `handler' at kernel
 * syscall vector `num'. */
static void
setup(int num, void *handler)
{
	_fs_sc2(116, num, (int)handler);
}

struct _fs_tlbent {
	int  num;
	void *handler;
};

/* Not const: the reference keeps this table in .data, not .rodata
 * (its kExitTLBHandler relocation is in .rel.data), confirmed from
 * the object -- presumably because SCE's own source doesn't mark it
 * const either. */
static struct _fs_tlbent tlbtab[6] = {
	{ 84, (void *)kExitTLBHandler },
	{ 85, (void *)kPutTLBEntry },
	{ 86, (void *)kSetTLBEntry },
	{ 87, (void *)kGetTLBEntry },
	{ 88, (void *)kProbeTLBEntry },
	{ 89, (void *)kExpandScratchPad },
};

void
InitTLBFunctions(void)
{
	struct _fs_tlbent *p = tlbtab;
	int i = 0;

	do {
		setup(p->num, p->handler);
		i++;
		p++;
	} while (i < 6);
}

int
PutTLBEntry(uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	return _fs_sc4(85, pm, hi, lo0, lo1);
}

int
iPutTLBEntry(uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	return _fs_sc4(-85, pm, hi, lo0, lo1);
}

int
SetTLBEntry(int index, uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	return _fs_sc5(86, index, pm, hi, lo0, lo1);
}

int
iSetTLBEntry(int index, uint32_t pm, uint32_t hi, uint32_t lo0, uint32_t lo1)
{
	return _fs_sc5(-86, index, pm, hi, lo0, lo1);
}

int
GetTLBEntry(int index, uint32_t *pm, uint32_t *hi, uint32_t *lo0, uint32_t *lo1)
{
	return _fs_sc5(87, index, (int)pm, (int)hi, (int)lo0, (int)lo1);
}

int
iGetTLBEntry(int index, uint32_t *pm, uint32_t *hi, uint32_t *lo0, uint32_t *lo1)
{
	return _fs_sc5(-87, index, (int)pm, (int)hi, (int)lo0, (int)lo1);
}

int
ProbeTLBEntry(uint32_t hi, uint32_t *pm, uint32_t *lo0, uint32_t *lo1)
{
	return _fs_sc4(88, hi, (int)pm, (int)lo0, (int)lo1);
}

int
iProbeTLBEntry(uint32_t hi, uint32_t *pm, uint32_t *lo0, uint32_t *lo1)
{
	return _fs_sc4(-88, hi, (int)pm, (int)lo0, (int)lo1);
}

int
ExpandScratchPad(uint32_t size)
{
	return _fs_sc1(89, size);
}

#endif /* FREESCE_SKY_STUBS */
