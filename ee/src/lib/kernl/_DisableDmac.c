/* _DisableDmac: raw kernel entry, syscall 23. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _DisableDmac(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _DisableDmac(int a)
{
	return _fs_sc1(23, a);
}

#endif
