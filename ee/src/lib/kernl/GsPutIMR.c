/* GsPutIMR: set the GS interrupt mask register (syscall 113), returning
 * the previous value. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

uint64_t
GsPutIMR(uint64_t imr)
{
	(void)imr;
	return 0;
}

#else

uint64_t
GsPutIMR(uint64_t imr)
{
	return _fs_sc1_64(113, imr);
}

#endif
