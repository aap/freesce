/* Deci2Call: the kernel's DECI2 manager entry (syscall 124).  Everything
 * in deci2.c is a call to this with a function number and a word array;
 * the manager decides what the words mean. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
Deci2Call(int func, void *param)
{
	(void)func;
	(void)param;
	return -1;
}

#else

int
Deci2Call(int func, void *param)
{
	return _fs_sc2(124, func, (int)param);
}

#endif
