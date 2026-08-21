/* _ReleaseAlarm: raw kernel entry, syscall 25. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _ReleaseAlarm(int id)
{
	(void)id;
	return 0;		/* no kernel on the simulator */
}

#else

int _ReleaseAlarm(int id)
{
	return _fs_sc1(25, id);
}

#endif
