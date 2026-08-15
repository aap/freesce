/* sceSifSetDma: queue a DMA transfer to the IOP over the SIF (syscall 119).
 *
 * The descriptor is the SDK's sceSifDmaData {data, addr, size, mode}; its
 * declaration belongs in a <sif.h> freesce has not reimplemented yet, so
 * libpad still gets it from the SDK's (or ps2sdk's sifdma.h).  Only the
 * pointer crosses this boundary, so the wrapper does not need the layout. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
sceSifSetDma(void *sdd, int len)
{
	(void)sdd; (void)len;
	return 0;		/* no IOP behind the simulator */
}

#else

int
sceSifSetDma(void *sdd, int len)
{
	return _fs_sc2(119, (int)sdd, len);
}

#endif
