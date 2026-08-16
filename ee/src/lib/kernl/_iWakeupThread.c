/* _iWakeupThread: the raw interrupt-context WakeupThread syscall
 * (number -52, verified against SCE klib.o @0x360: li v1,-52;
 * syscall).  The public iWakeupThread is the thread.o wrapper in
 * iWakeupThread.c, not this stub. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
_iWakeupThread(int tid)
{
	(void)tid;
	return 0;
}

#else

int
_iWakeupThread(int tid)
{
	return _fs_sc1(-52, tid);
}

#endif
