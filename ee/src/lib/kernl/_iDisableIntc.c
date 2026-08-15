/* _iDisableIntc: raw kernel entry, syscall -27 (interrupt context). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iDisableIntc(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _iDisableIntc(int a)
{
	return _fs_sc1(-27, a);
}

#endif
