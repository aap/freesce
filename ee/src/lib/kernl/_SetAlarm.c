/* _SetAlarm: raw kernel entry, syscall 24. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	(void)time; (void)handler; (void)arg;
	return 0;		/* no kernel on the simulator */
}

#else

int _SetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	return _fs_sc3(24, (int)time, (int)handler, (int)arg);
}

#endif
