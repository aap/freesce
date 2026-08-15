/* RemoveDmacHandler: unregister a DMAC handler (syscall 19). */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
RemoveDmacHandler(int dmac, int hid)
{
	(void)dmac; (void)hid;
	return 0;
}

#else

int
RemoveDmacHandler(int dmac, int hid)
{
	return _fs_sc2(19, dmac, hid);
}

#endif
