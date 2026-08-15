/* AddIntcHandler: register an INTC handler (syscall 16). */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
AddIntcHandler(int intc, int (*handler)(int), int next)
{
	(void)intc; (void)handler; (void)next;
	return 0;		/* no kernel to register with */
}

#else

int
AddIntcHandler(int intc, int (*handler)(int), int next)
{
	return _fs_sc3(16, intc, (int)handler, next);
}

#endif
