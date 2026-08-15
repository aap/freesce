/* WaitSema: take one count, blocking until there is one (syscall 68). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
WaitSema(int sid)
{
	(void)sid;
	return -1;
}

#else

int
WaitSema(int sid)
{
	return _fs_sc1(68, sid);
}

#endif
