/* _iEnableIntc: raw kernel entry, syscall -26 (interrupt context). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iEnableIntc(int a)
{
	(void)a;
	return 0;		/* no kernel on the simulator */
}

#else

int _iEnableIntc(int a)
{
	return _fs_sc1(-26, a);
}

#endif
