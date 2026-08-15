/* isceSifSetDChain: sceSifSetDChain from interrupt context (syscall -120).
 * The SIF0 handler runs at interrupt level and rearms the chain itself. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

void
isceSifSetDChain(void)
{
	/* no SIF behind the simulator */
}

#else

void
isceSifSetDChain(void)
{
	_fs_sc0(-120);
}

#endif
