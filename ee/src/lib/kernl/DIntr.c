/* DIntr: disable interrupts, reporting whether they had been enabled.
 *
 * SCE's version loops: `di' does not take effect until the pipeline has
 * drained, so it re-reads Status.EIE after a sync.p and retries until the
 * bit is actually clear.  Without that a caller can return from DIntr with
 * interrupts still live.  Read off SCE's diei.o.
 */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
DIntr(void)
{
	/* Interrupts are never enabled on the simulator -- see EnableInt.c
	 * for why crt0 does not `ei' there -- so report "was disabled" and
	 * leave the callers' EIntr a no-op too. */
	return 0;
}

#else

int
DIntr(void)
{
	if(!_fs_eie())
		return 0;
	do{
		__asm__ volatile("di\n\tsync.p" ::: "memory");
	}while(_fs_eie());
	return 1;
}

#endif
