/* _EnableIntc: raw kernel entry, syscall 20. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _EnableIntc(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _EnableIntc(int a)
{
	return _fs_sc1(20, a);
}

#endif
