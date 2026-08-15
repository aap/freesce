/* isceSifDmaStat: sceSifDmaStat from interrupt context (syscall -118). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
isceSifDmaStat(unsigned int id)
{
	(void)id;
	return -1;
}

#else

int
isceSifDmaStat(unsigned int id)
{
	return _fs_sc1(-118, (int)id);
}

#endif
