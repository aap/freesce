/* sceSifSetDChain: arm the SIF0 (IOP->EE) receive DMA chain (syscall 120).
 * Called after every packet the command layer takes off SIF0, to hand the
 * channel back to the hardware. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

void
sceSifSetDChain(void)
{
	/* no SIF behind the simulator */
}

#else

void
sceSifSetDChain(void)
{
	_fs_sc0(120);
}

#endif
