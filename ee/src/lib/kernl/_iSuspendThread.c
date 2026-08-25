/* _iSuspendThread: raw kernel entry, syscall -56 (interrupt context).
 * New at 2.4 -- 1.0/2.0's plain "iSuspendThread" is klib.o's own raw
 * slot at the same number; 2.4 renames that slot to _iSuspendThread
 * and hands the public name to thread.o's real wrapper in thread.c,
 * same split as _iWakeupThread / iWakeupThread.c. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iSuspendThread(int tid)
{
	(void)tid;
	return 0;		/* no kernel on the simulator */
}

#else

int _iSuspendThread(int tid)
{
	return _fs_sc1(-56, tid);
}

#endif
