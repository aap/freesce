/* DeleteSema: destroy a semaphore (syscall 65). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
DeleteSema(int sid)
{
	(void)sid;
	return -1;
}

#else

int
DeleteSema(int sid)
{
	return _fs_sc1(65, sid);
}

#endif
