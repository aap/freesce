/* VSync: wait for the start of the next vertical blank.
 *
 * Not a syscall.  SCE's glue.o polls INTC_STAT bit 2 (VBLANK_START)
 * directly: clear the latched bit, spin until it sets again, then clear it
 * once more so the next call starts from a known state.  Both writes are
 * bracketed by DIntr/EIntr, because a handler that ran in between could
 * clear the bit first and cost a whole field.
 */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
VSync(void)
{
	/* Nothing raises VBLANK_START in the simulator, so the poll below
	 * would never return.  Report the field as already elapsed. */
	return 0;
}

#else

int
VSync(void)
{
	int en;

	en = DIntr();
	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	__asm__ volatile("sync" ::: "memory");
	if(en)
		EIntr();

	while((*_FS_INTC_STAT & _FS_INTC_VB_ON) == 0)
		;

	en = DIntr();
	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	__asm__ volatile("sync" ::: "memory");
	if(en)
		EIntr();
	return 0;
}

#endif
