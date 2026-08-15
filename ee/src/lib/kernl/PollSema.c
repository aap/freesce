/* PollSema: take one count if there is one, never blocking (syscall 69). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
PollSema(int sid)
{
	(void)sid;
	return -1;
}

#else

int
PollSema(int sid)
{
	return _fs_sc1(69, sid);
}

#endif
