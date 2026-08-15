/* SleepThread: block the calling thread until someone wakes it (syscall 50). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
SleepThread(void)
{
	return 0;
}

#else

int
SleepThread(void)
{
	return _fs_sc0(50);
}

#endif
