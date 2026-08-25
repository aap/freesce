/* intr.c -- 2.0 libkernl member intr.o.  Brand new at 2.0: 1.0's
 * klib.o has EnableIntc/DisableIntc/EnableDmac/DisableDmac/SetAlarm/
 * ReleaseAlarm (and their i-variants) as plain raw-syscall table
 * entries (same slot numbers, see klib.c's own history).  This member
 * supersedes those six 1.0 syscall slots (and six i-variants) with
 * real logic: each thread-context entry point brackets the same raw
 * syscall (now renamed with a leading underscore, see _EnableIntc.c
 * etc.) in a DIntr/EIntr-shaped critical section, fully inlined --
 * intr.o has no external relocations besides the six raw syscalls
 * (confirmed from the reference's .rel.text), the same pattern
 * cache.o's SyncDCache/InvalidDCache already established.  The six
 * i-variants are trivial: call the interrupt-context raw syscall, one
 * `sync', return -- no critical section needed since interrupt
 * context is already atomic.
 *
 * Reversed from DTL-S12010 libkernl.a(intr.o); built with
 * 2.9-ee-990721 (make kernl-check).
 *
 * PARTIAL 2.4 diff-forward: SetAlarm/ReleaseAlarm/iSetAlarm/
 * iReleaseAlarm dropped from this file -- confirmed absent from the
 * real 2.4 intr.o (extracted-object diff against
 * /usr/local/sce_24/ee/lib/libkernl.a), moved back into klib.o's own
 * raw table under new syscall numbers, see klib.c's header comment.
 * EnableIntc/DisableIntc/EnableDmac/DisableDmac and their i-variants
 * are still here, confirmed present in the real 2.4 intr.o under the
 * same names -- but not yet diffed for internal changes, and the real
 * 2.4 intr.o also gains a new function, QueryIntrContext, not
 * implemented here yet (no prior art anywhere in this tree; real logic
 * not yet reversed). intr.o is not fully 2.4-diffed, just missing the
 * four retired functions.
 */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

/* Same reasoning as cache.c: the real bodies below issue a real `ei'
 * on their taken path, which EnableInt.c already documents as unsafe
 * on the SKY simulator -- skip the bracket and the raw syscall
 * entirely, matching klib.c's own former stub bodies for these names. */

int EnableIntc(int intc)   { (void)intc; return 0; }
int DisableIntc(int intc)  { (void)intc; return 0; }
int EnableDmac(int dmac)   { (void)dmac; return 0; }
int DisableDmac(int dmac)  { (void)dmac; return 0; }

int iEnableIntc(int intc)  { (void)intc; return 0; }
int iDisableIntc(int intc) { (void)intc; return 0; }
int iEnableDmac(int dmac)  { (void)dmac; return 0; }
int iDisableDmac(int dmac) { (void)dmac; return 0; }

#else

int
DisableIntc(int intc)
{
	unsigned int flag;
	int rv;

	flag = _fs_eie();
	if (flag) {
		do {
			__asm__ volatile("di\n\tsync.p" ::: "memory");
		} while (_fs_eie());
	}
	rv = _DisableIntc(intc);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		__asm__ volatile("ei" ::: "memory");
	return rv;
}

int
EnableIntc(int intc)
{
	unsigned int flag;
	int rv;

	flag = _fs_eie();
	if (flag) {
		do {
			__asm__ volatile("di\n\tsync.p" ::: "memory");
		} while (_fs_eie());
	}
	rv = _EnableIntc(intc);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		__asm__ volatile("ei" ::: "memory");
	return rv;
}

int
DisableDmac(int dmac)
{
	unsigned int flag;
	int rv;

	flag = _fs_eie();
	if (flag) {
		do {
			__asm__ volatile("di\n\tsync.p" ::: "memory");
		} while (_fs_eie());
	}
	rv = _DisableDmac(dmac);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		__asm__ volatile("ei" ::: "memory");
	return rv;
}

int
EnableDmac(int dmac)
{
	unsigned int flag;
	int rv;

	flag = _fs_eie();
	if (flag) {
		do {
			__asm__ volatile("di\n\tsync.p" ::: "memory");
		} while (_fs_eie());
	}
	rv = _EnableDmac(dmac);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		__asm__ volatile("ei" ::: "memory");
	return rv;
}

int
iEnableIntc(int intc)
{
	int rv = _iEnableIntc(intc);
	__asm__ volatile("sync" ::: "memory");
	return rv;
}

int
iDisableIntc(int intc)
{
	int rv = _iDisableIntc(intc);
	__asm__ volatile("sync" ::: "memory");
	return rv;
}

int
iEnableDmac(int dmac)
{
	int rv = _iEnableDmac(dmac);
	__asm__ volatile("sync" ::: "memory");
	return rv;
}

int
iDisableDmac(int dmac)
{
	int rv = _iDisableDmac(dmac);
	__asm__ volatile("sync" ::: "memory");
	return rv;
}

#endif /* FREESCE_SKY_STUBS */
