/* _DisableIntc: raw kernel entry, syscall 21. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _DisableIntc(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _DisableIntc(int a)
{
	return _fs_sc1(21, a);
}

#endif
