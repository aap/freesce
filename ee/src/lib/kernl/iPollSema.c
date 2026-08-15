/* iPollSema: PollSema from interrupt context (syscall -70). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
iPollSema(int sid)
{
	(void)sid;
	return -1;
}

#else

int
iPollSema(int sid)
{
	return _fs_sc1(-70, sid);
}

#endif
