/* _iDisableDmac: raw kernel entry, syscall -29 (interrupt context). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iDisableDmac(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _iDisableDmac(int a)
{
	return _fs_sc1(-29, a);
}

#endif
