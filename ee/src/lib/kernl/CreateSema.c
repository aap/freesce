/* CreateSema: make a counting semaphore (syscall 64).  Returns its id, or
 * negative on failure. */
#include "libkernl.h"
#include <eekernel.h>

#ifdef FREESCE_SKY_STUBS

int
CreateSema(struct SemaParam *param)
{
	(void)param;
	return -1;
}

#else

int
CreateSema(struct SemaParam *param)
{
	return _fs_sc1(64, (int)param);
}

#endif
