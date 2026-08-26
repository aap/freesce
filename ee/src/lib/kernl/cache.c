/* cache.c -- 2.0 EE-side D-cache range operations (libkernl member
 * cache.o).  Brand new at 2.0: 1.0's klib.o has SyncDCache/iSyncDCache
 * as plain raw-syscall table entries (see klib.c) and no
 * InvalidDCache/iInvalidDCache at all.  This member supersedes those
 * two 1.0 syscall slots with real logic and adds the two new names.
 *
 * All four public entry points share one static two-way cache walk
 * (_sceSDC for Sync == writeback, _sceIDC for Invalid), which for each
 * of the D-cache's 64 index * 2 way lines: loads the line's tag
 * (`cache 0x10,<way>(index)`, Index Load Tag), reconstructs the
 * physical address it currently caches (TagLo & 0xfffff000, plus the
 * index), and if that address falls in [lo,hi], performs the
 * writeback (`cache 0x14,...`) or invalidate (`cache 0x16,...`) op on
 * just that line -- never a full cache flush.  SyncDCache/
 * InvalidDCache additionally bracket the walk with a DIntr/EIntr-
 * shaped critical section (fully inlined, not a call -- cache.o has
 * no external relocations at all, confirmed from the reference's
 * .rel.text: the only two targets are its own _sceSDC/_sceIDC), and
 * round the caller's [start,end) down to 64-byte (one cache line)
 * boundaries before the walk. The i-variants skip the critical
 * section (already atomic in interrupt context) and tail-call
 * straight into the walk.
 *
 * Reversed from DTL-S12010 libkernl.a(cache.o); built with
 * 2.9-ee-990721 (make kernl-check).
 *
 * 2.4 diff-forward (landed): SyncDCache/InvalidDCache's inlined
 * `di\n\tsync.p`-spin-loop and bare `ei` are replaced by calls to the
 * already-existing DIntr()/EIntr() (same swap as intr.o's four
 * wrappers) -- confirmed via extracted-object diff against the real
 * 2.4 cache.o (.text +16B, 2 new external relocations, exactly the two
 * new `jal`s). The `flag = _fs_eie(); if (flag) ...` gate itself is
 * untouched. `_sceSDC`/`_sceIDC`/`iSyncDCache`/`iInvalidDCache` are
 * unchanged (identical sizes at both vintages, confirmed).
 */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

/* The simulator has no cache to walk (see FlushCache.c) and `ei' raises
 * a spurious interrupt there (see EnableInt.c) -- skip the DIntr/EIntr-
 * shaped bracket and the walk entirely, same as the other SKY stubs. */

void SyncDCache(void *start, void *end)
{
	(void)start; (void)end;
}

void iSyncDCache(void *start, void *end)
{
	(void)start; (void)end;
}

void InvalidDCache(void *start, void *end)
{
	(void)start; (void)end;
}

void iInvalidDCache(void *start, void *end)
{
	(void)start; (void)end;
}

#else

static __inline__ unsigned int
_fs_tagaddr(unsigned int mask)
{
	unsigned int v;
	__asm__ volatile(".set noreorder\n\tmfc0 %0, $28\n\tand %0, %0, %1\n\t.set reorder"
			 : "=&r"(v) : "r"(mask));
	return v;
}

void
_sceSDC(unsigned int lo, unsigned int hi)
{
	int a2;

	for (a2 = 0; a2 < 4096; a2 += 64) {
		unsigned int tag;

		__asm__ volatile("sync" ::: "memory");
		__asm__ volatile("cache 0x10, 0(%0)" :: "r"(a2) : "memory");
		__asm__ volatile("sync" ::: "memory");
		tag = _fs_tagaddr(0xfffff000) + a2;
		if (tag >= lo && tag <= hi) {
			__asm__ volatile("sync" ::: "memory");
			__asm__ volatile("cache 0x14, 0(%0)" :: "r"(a2) : "memory");
			__asm__ volatile("sync" ::: "memory");
		}

		__asm__ volatile("sync" ::: "memory");
		__asm__ volatile("cache 0x10, 1(%0)" :: "r"(a2) : "memory");
		__asm__ volatile("sync" ::: "memory");
		tag = _fs_tagaddr(0xfffff000) + a2;
		if (tag >= lo && tag <= hi) {
			__asm__ volatile("sync" ::: "memory");
			__asm__ volatile("cache 0x14, 1(%0)" :: "r"(a2) : "memory");
			__asm__ volatile("sync" ::: "memory");
		}
		__asm__ volatile("sync" ::: "memory");
	}
}

void
SyncDCache(void *start, void *end)
{
	unsigned int flag;

	/* open-coded, masking the same variable -- see intr.c */
	__asm__ volatile("mfc0 %0, $12" : "=r"(flag));
	flag &= 0x00010000;
	if (flag)
		DIntr();
	_sceSDC((unsigned int)start & ~0x3f, (unsigned int)end & ~0x3f);
	if (flag)
		EIntr();
}

void
iSyncDCache(void *start, void *end)
{
	_sceSDC((unsigned int)start & ~0x3f, (unsigned int)end & ~0x3f);
}

void
_sceIDC(unsigned int lo, unsigned int hi)
{
	int a2;

	for (a2 = 0; a2 < 4096; a2 += 64) {
		unsigned int tag;

		__asm__ volatile("sync" ::: "memory");
		__asm__ volatile("cache 0x10, 0(%0)" :: "r"(a2) : "memory");
		__asm__ volatile("sync" ::: "memory");
		tag = _fs_tagaddr(0xfffff000) + a2;
		if (tag >= lo && tag <= hi) {
			__asm__ volatile("sync" ::: "memory");
			__asm__ volatile("cache 0x16, 0(%0)" :: "r"(a2) : "memory");
			__asm__ volatile("sync" ::: "memory");
		}

		__asm__ volatile("sync" ::: "memory");
		__asm__ volatile("cache 0x10, 1(%0)" :: "r"(a2) : "memory");
		__asm__ volatile("sync" ::: "memory");
		tag = _fs_tagaddr(0xfffff000) + a2;
		if (tag >= lo && tag <= hi) {
			__asm__ volatile("sync" ::: "memory");
			__asm__ volatile("cache 0x16, 1(%0)" :: "r"(a2) : "memory");
			__asm__ volatile("sync" ::: "memory");
		}
		__asm__ volatile("sync" ::: "memory");
	}
}

void
InvalidDCache(void *start, void *end)
{
	unsigned int flag;

	/* open-coded, masking the same variable -- see intr.c */
	__asm__ volatile("mfc0 %0, $12" : "=r"(flag));
	flag &= 0x00010000;
	if (flag)
		DIntr();
	_sceIDC((unsigned int)start & ~0x3f, (unsigned int)end & ~0x3f);
	if (flag)
		EIntr();
}

void
iInvalidDCache(void *start, void *end)
{
	_sceIDC((unsigned int)start & ~0x3f, (unsigned int)end & ~0x3f);
}

#endif /* FREESCE_SKY_STUBS */
