/* _iReleaseAlarm: raw kernel entry, syscall -31 (interrupt context). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iReleaseAlarm(int id)
{
	(void)id;
	return 0;		/* no kernel on the simulator */
}

#else

int _iReleaseAlarm(int id)
{
	return _fs_sc1(-31, id);
}

#endif
