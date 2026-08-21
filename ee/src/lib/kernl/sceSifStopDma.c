/* sceSifStopDma: NEW at 2.0 (kernel syscall 107 -- 1.0's klib.o still
 * has this slot as an unnamed RFU107; DTL-S12010's klib.o gives it
 * this real name).  A plain raw syscall, no DIntr/EIntr wrapper
 * unlike intr.c's names, so it gets no underscore-prefixed sibling. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
sceSifStopDma(int id)
{
	(void)id;
	return 0;
}

#else

int
sceSifStopDma(int id)
{
	return _fs_sc1(107, id);
}

#endif
