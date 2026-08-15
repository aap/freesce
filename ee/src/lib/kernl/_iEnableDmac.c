/* _iEnableDmac: raw kernel entry, syscall -28 (interrupt context). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iEnableDmac(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _iEnableDmac(int a)
{
	return _fs_sc1(-28, a);
}

#endif
