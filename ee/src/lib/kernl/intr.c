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

int
SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	(void)time; (void)handler; (void)arg;
	return 0;
}

int ReleaseAlarm(int id)   { (void)id; return 0; }

int iEnableIntc(int intc)  { (void)intc; return 0; }
int iDisableIntc(int intc) { (void)intc; return 0; }
int iEnableDmac(int dmac)  { (void)dmac; return 0; }
int iDisableDmac(int dmac) { (void)dmac; return 0; }

int
iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	(void)time; (void)handler; (void)arg;
	return 0;
}

int iReleaseAlarm(int id)  { (void)id; return 0; }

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
SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	unsigned int flag;
	int rv;

	flag = _fs_eie();
	if (flag) {
		do {
			__asm__ volatile("di\n\tsync.p" ::: "memory");
		} while (_fs_eie());
	}
	rv = _SetAlarm(time, handler, arg);
	__asm__ volatile("sync" ::: "memory");
	if (flag)
		__asm__ volatile("ei" ::: "memory");
	return rv;
}

int
ReleaseAlarm(int id)
{
	unsigned int flag;
	int rv;

	flag = _fs_eie();
	if (flag) {
		do {
			__asm__ volatile("di\n\tsync.p" ::: "memory");
		} while (_fs_eie());
	}
	rv = _ReleaseAlarm(id);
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

int
iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	int rv = _iSetAlarm(time, handler, arg);
	__asm__ volatile("sync" ::: "memory");
	return rv;
}

int
iReleaseAlarm(int id)
{
	int rv = _iReleaseAlarm(id);
	__asm__ volatile("sync" ::: "memory");
	return rv;
}

#endif /* FREESCE_SKY_STUBS */
