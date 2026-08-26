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
 * 2.4 diff-forward (landed): SetAlarm/ReleaseAlarm/iSetAlarm/
 * iReleaseAlarm dropped from this file -- confirmed absent from the
 * real 2.4 intr.o (extracted-object diff against
 * /usr/local/sce_24/ee/lib/libkernl.a), moved back into klib.o's own
 * raw table under new syscall numbers, see klib.c's header comment.
 * The four thread-context wrappers (EnableIntc/DisableIntc/
 * EnableDmac/DisableDmac) each grow by one instruction (100B->104B):
 * their inlined `di\n\tsync.p`-spin-loop and bare `ei` are replaced by
 * calls to the already-existing DIntr()/EIntr() (DIntr.c/EIntr.c,
 * already in KERNLFUNCS for other callers) -- same `flag = _fs_eie();
 * if (flag) ...; ...; if (flag) ...;` gate, just calling out instead
 * of inlining the asm, confirmed via extracted-object diff (the
 * pre-existing `flag` check against Status.EIE, 0x00010000, is
 * untouched; only the two inlined asm blocks become `jal`s). The
 * i-variants are unchanged (same 32B/8-instruction shape both
 * vintages). New at 2.4: `QueryIntrContext` (eekernel.h already
 * declares it), first function in the object -- reads COP0 Status,
 * returns whether Status.IE (bit 0) is clear (i.e. interrupts
 * currently masked). No prior art anywhere in the tree; reversed
 * directly from the object's 4-instruction body.
 */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

/* Same reasoning as cache.c: the real bodies below issue a real `ei'
 * on their taken path, which EnableInt.c already documents as unsafe
 * on the SKY simulator -- skip the bracket and the raw syscall
 * entirely, matching klib.c's own former stub bodies for these names. */

int QueryIntrContext(void) { return 0; }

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
QueryIntrContext(void)
{
	int status;

	__asm__ volatile("mfc0 %0, $12" : "=r"(status));
	return (status ^ 1) & 1;
}

int
DisableIntc(int intc)
{
	unsigned int flag;
	int rv;

	/* open-coded rather than flag = _fs_eie(): masking the SAME
	 * variable the asm wrote lets the status read coalesce straight
	 * into flag's register, matching the reference's mfc0-into-s0 */
	__asm__ volatile("mfc0 %0, $12" : "=r"(flag));
	flag &= 0x00010000;
	if (flag)
		DIntr();
	rv = _DisableIntc(intc);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		EIntr();
	return rv;
}

int
EnableIntc(int intc)
{
	unsigned int flag;
	int rv;

	/* open-coded rather than flag = _fs_eie(): masking the SAME
	 * variable the asm wrote lets the status read coalesce straight
	 * into flag's register, matching the reference's mfc0-into-s0 */
	__asm__ volatile("mfc0 %0, $12" : "=r"(flag));
	flag &= 0x00010000;
	if (flag)
		DIntr();
	rv = _EnableIntc(intc);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		EIntr();
	return rv;
}

int
DisableDmac(int dmac)
{
	unsigned int flag;
	int rv;

	/* open-coded rather than flag = _fs_eie(): masking the SAME
	 * variable the asm wrote lets the status read coalesce straight
	 * into flag's register, matching the reference's mfc0-into-s0 */
	__asm__ volatile("mfc0 %0, $12" : "=r"(flag));
	flag &= 0x00010000;
	if (flag)
		DIntr();
	rv = _DisableDmac(dmac);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		EIntr();
	return rv;
}

int
EnableDmac(int dmac)
{
	unsigned int flag;
	int rv;

	/* open-coded rather than flag = _fs_eie(): masking the SAME
	 * variable the asm wrote lets the status read coalesce straight
	 * into flag's register, matching the reference's mfc0-into-s0 */
	__asm__ volatile("mfc0 %0, $12" : "=r"(flag));
	flag &= 0x00010000;
	if (flag)
		DIntr();
	rv = _EnableDmac(dmac);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		EIntr();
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
