/* WakeupThread: wake a sleeping thread (syscall 51). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
WakeupThread(int tid)
{
	(void)tid;
	return 0;
}

#else

int
WakeupThread(int tid)
{
	return _fs_sc1(51, tid);
}

#endif
