/* AddDmacHandler2: as AddIntcHandler, with a handler argument.  Same
 * syscall (18); the kernel takes the extra word in $7. */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
AddDmacHandler2(int dmac, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	(void)dmac; (void)handler; (void)next; (void)arg;
	return 0;
}

#else

int
AddDmacHandler2(int dmac, int (*handler)(int, void *, void *), int next,
		void *arg)
{
	return _fs_sc4(18, dmac, (int)handler, next, (int)arg);
}

#endif
