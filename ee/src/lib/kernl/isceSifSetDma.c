/* isceSifSetDma: sceSifSetDma from interrupt context (syscall -119).
 * The descriptor is <sif.h>'s sceSifDmaData; only the pointer crosses
 * this boundary, so the wrapper does not need the layout. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

unsigned int
isceSifSetDma(void *sdd, int len)
{
	(void)sdd;
	(void)len;
	return 0;
}

#else

unsigned int
isceSifSetDma(void *sdd, int len)
{
	return (unsigned int)_fs_sc2(-119, (int)sdd, len);
}

#endif
