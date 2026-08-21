/* _iSetAlarm: raw kernel entry, syscall -30 (interrupt context). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int _iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	(void)time; (void)handler; (void)arg;
	return 0;		/* no kernel on the simulator */
}

#else

int _iSetAlarm(uint16_t time, void (*handler)(int, uint16_t, void *), void *arg)
{
	return _fs_sc3(-30, (int)time, (int)handler, (int)arg);
}

#endif
