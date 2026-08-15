/* SignalSema: release one count, waking a waiter (syscall 66). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
SignalSema(int sid)
{
	(void)sid;
	return -1;
}

#else

int
SignalSema(int sid)
{
	return _fs_sc1(66, sid);
}

#endif
