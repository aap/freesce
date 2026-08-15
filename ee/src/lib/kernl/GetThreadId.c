/* GetThreadId: the calling thread's id (syscall 47). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
GetThreadId(void)
{
	return 1;
}

#else

int
GetThreadId(void)
{
	return _fs_sc0(47);
}

#endif
