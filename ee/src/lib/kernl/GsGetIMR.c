/* GsGetIMR: read the GS interrupt mask register (syscall 112). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

uint64_t
GsGetIMR(void)
{
	return 0;
}

#else

uint64_t
GsGetIMR(void)
{
	return _fs_sc0_64(112);
}

#endif
