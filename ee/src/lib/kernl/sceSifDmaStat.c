/* sceSifDmaStat: has the transfer sceSifSetDma queued finished (syscall
 * 118)?  Negative once it has completed. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
sceSifDmaStat(int id)
{
	(void)id;
	return -1;		/* always "already done" */
}

#else

int
sceSifDmaStat(int id)
{
	return _fs_sc1(118, id);
}

#endif
