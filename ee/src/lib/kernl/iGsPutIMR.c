/* iGsPutIMR: GsPutIMR from interrupt context (syscall -113). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

uint64_t
iGsPutIMR(uint64_t imr)
{
	(void)imr;
	return 0;
}

#else

uint64_t
iGsPutIMR(uint64_t imr)
{
	return _fs_sc1_64(-113, imr);
}

#endif
