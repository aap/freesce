/* _iRotateThreadReadyQueue: raw kernel entry, syscall -44 (interrupt
 * context).  The public iRotateThreadReadyQueue is thread.o's wrapper
 * in thread.c, not this stub -- same split as _iWakeupThread /
 * iWakeupThread.c. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iRotateThreadReadyQueue(int prio)
{
	(void)prio;
	return 0;		/* no kernel on the simulator */
}

#else

int _iRotateThreadReadyQueue(int prio)
{
	return _fs_sc1(-44, prio);
}

#endif
