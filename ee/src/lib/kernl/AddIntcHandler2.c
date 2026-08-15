/* AddIntcHandler2: as AddIntcHandler, with a handler argument.  Same
 * syscall (16); the kernel takes the extra word in $7. */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
AddIntcHandler2(int intc, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	(void)intc; (void)handler; (void)next; (void)arg;
	return 0;
}

#else

int
AddIntcHandler2(int intc, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	return _fs_sc4(16, intc, (int)handler, next, (int)arg);
}

#endif
