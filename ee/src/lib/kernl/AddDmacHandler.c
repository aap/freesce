/* AddDmacHandler: register a DMAC handler (syscall 18). */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
AddDmacHandler(int dmac, int (*handler)(int), int next)
{
	(void)dmac; (void)handler; (void)next;
	return 0;		/* no kernel to register with */
}

#else

int
AddDmacHandler(int dmac, int (*handler)(int), int next)
{
	return _fs_sc3(18, dmac, (int)handler, next);
}

#endif
