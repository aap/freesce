/* iSignalSema: SignalSema from interrupt context (syscall -67).  Its own
 * number rather than the negation of SignalSema's 66 -- see libkernl.h. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
iSignalSema(int sid)
{
	(void)sid;
	return -1;
}

#else

int
iSignalSema(int sid)
{
	return _fs_sc1(-67, sid);
}

#endif
