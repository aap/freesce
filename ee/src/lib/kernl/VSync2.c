/* VSync2: like VSync, but it cannot be left waiting for a field that has
 * already gone by.
 *
 * SCE's glue.o asks the kernel to set two flags -- one at vblank start,
 * one at vblank end -- with SetVSyncFlag, then polls INTC_STAT bit 2 the
 * way VSync does, but also gives up as soon as the start flag appears.
 * That is the point of the second entry point: the INTC bit alone can be
 * missed, the flag cannot.
 */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int64_t
VSync2(void)
{
	return 0;		/* no vblank in the simulator; see VSync.c */
}

#else

int64_t
VSync2(void)
{
	/* volatile: a kernel handler writes these behind the compiler's
	 * back, so the read in the poll below must not be hoisted out. */
	volatile int flag0, flag1;
	int en;

	flag0 = 0;
	flag1 = 0;
	SetVSyncFlag((int *)&flag0, (int *)&flag1);

	en = DIntr();
	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	__asm__ volatile("sync" ::: "memory");
	if(en)
		EIntr();

	while((*_FS_INTC_STAT & _FS_INTC_VB_ON) == 0)
		if(flag0)
			break;

	en = DIntr();
	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	__asm__ volatile("sync" ::: "memory");
	if(en)
		EIntr();
	return 0;
}

#endif
