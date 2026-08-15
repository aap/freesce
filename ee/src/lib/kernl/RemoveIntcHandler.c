/* RemoveIntcHandler: unregister an INTC handler (syscall 17). */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
RemoveIntcHandler(int intc, int hid)
{
	(void)intc; (void)hid;
	return 0;
}

#else

int
RemoveIntcHandler(int intc, int hid)
{
	return _fs_sc2(17, intc, hid);
}

#endif
