/* _EnableDmac: raw kernel entry, syscall 22. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _EnableDmac(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _EnableDmac(int a)
{
	return _fs_sc1(22, a);
}

#endif
